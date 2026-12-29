#include "draw.h"
#include <algorithm>
#include <cmath>
#include <objidl.h>
namespace Gdiplus { using std::min; using std::max; }       // its headers want them, and windows.h defines none
#include <gdiplus.h>

using calc32::Color;
using calc32::Fill;
using calc32::Look;
using calc32::Part;

namespace calc32 {
struct EmbeddedFile { const char *name, *text; };
extern const EmbeddedFile themeFiles[];                     // made by CMake from shared/themes; the last one is empty
}

static COLORREF rgb(Color c) { return RGB(c >> 16 & 255, c >> 8 & 255, c & 255); }
static Gdiplus::Color plus(Color c, int alpha = 255) { return { BYTE(alpha), BYTE(c >> 16), BYTE(c >> 8), BYTE(c) }; }
static Color mix(Color a, Color b, int percent)             // of a
{
    Color result = 0;
    for (int shift : { 16, 8, 0 }) result |= ((a >> shift & 255) * percent + (b >> shift & 255) * (100 - percent)) / 100 << shift;
    return result;
}

const std::vector<Theme> &themes()
{
    static const std::vector<Theme> all = [] {
        std::vector<Theme> list;
        for (const calc32::EmbeddedFile *f = calc32::themeFiles; f->name; f++)
            list.insert(std::string(f->name) == "light" ? list.begin() : list.end(), Theme { f->name, calc32::StyleSheet(f->text) });
        return list;
    }();
    return all;
}

std::wstring wide(const std::string &utf8)
{
    std::wstring s(size_t(MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), nullptr, 0)), L' ');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), &s[0], int(s.size()));
    return s;
}

std::string narrow(const std::wstring &utf16)
{
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, utf16.data(), int(utf16.size()), nullptr, 0, nullptr, nullptr)), ' ');
    WideCharToMultiByte(CP_UTF8, 0, utf16.data(), int(utf16.size()), &s[0], int(s.size()), nullptr, nullptr);
    return s;
}

const char *roleName(calc32::Role role)
{
    static const char *const names[] = { "", "digit", "operator", "equals", "function", "simple", "memory", "clear", "statistics", "bit-number" };
    return names[int(role)];
}

Drawing::Drawing()  { Gdiplus::GdiplusStartupInput input; Gdiplus::GdiplusStartup(&m_token, &input, nullptr); }
Drawing::~Drawing() { Gdiplus::GdiplusShutdown(m_token); }

Canvas::Canvas(HDC target, const RECT &area) : m_target(target), m_dc(CreateCompatibleDC(target)),
    m_bitmap(CreateCompatibleBitmap(target, std::max(area.right - area.left, 1L), std::max(area.bottom - area.top, 1L))),
    m_old(SelectObject(m_dc, m_bitmap)), m_area(area)
{
    SetViewportOrgEx(m_dc, -area.left, -area.top, nullptr);
}

Canvas::~Canvas()
{
    BitBlt(m_target, m_area.left, m_area.top, m_area.right - m_area.left, m_area.bottom - m_area.top, m_dc, m_area.left, m_area.top, SRCCOPY);
    SelectObject(m_dc, m_old);
    DeleteObject(m_bitmap);
    DeleteDC(m_dc);
}

// ---------- the theme ----------

Painter::~Painter() { for (const auto &f : m_fonts) DeleteObject(f.second); }

void Painter::set(const Theme &theme, double scale)
{
    m_theme = &theme;
    m_scale = scale;
    for (const auto &f : m_fonts) DeleteObject(f.second);
    m_fonts.clear();
}

int Painter::px(double size) const { return int(std::lround(size * m_scale)); }
COLORREF Painter::palette(const char *key) const { return rgb(m_theme->style.palette(key)); }

bool Painter::dark() const
{
    const COLORREF c = palette("window");
    return GetRValue(c) + GetGValue(c) + GetBValue(c) < 3 * 128;
}

HFONT Painter::font(int size, bool bold)
{
    for (const auto &f : m_fonts) if (f.first == std::make_pair(size, bold)) return f.second;
    // Tahoma has only one bold, a very heavy one; the calculator of Windows 10 uses this
    HFONT f = CreateFontW(-px(size), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, bold ? L"Segoe UI Semibold" : L"Tahoma");
    m_fonts.push_back({ { size, bold }, f });
    return f;
}

HFONT Painter::barFont()
{
    HDC dc = GetDC(nullptr);
    int size = 11;
    for (;; size--) {
        TEXTMETRICW metrics;
        const HGDIOBJ old = SelectObject(dc, font(size));
        GetTextMetricsW(dc, &metrics);
        SelectObject(dc, old);
        if (metrics.tmHeight <= m_barHeight || size == 4) break;
    }
    ReleaseDC(nullptr, dc);
    return font(size);
}

// ---------- drawing ----------

void Painter::fill(HDC dc, const RECT &r, COLORREF color) const
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, HBRUSH(GetStockObject(DC_BRUSH)));
}

void Painter::text(HDC dc, RECT r, const std::wstring &text, COLORREF color, HFONT font, UINT format) const
{
    const HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), int(text.size()), &r, format | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(dc, old);
}

static void roundRect(Gdiplus::GraphicsPath &path, const Gdiplus::RectF &r, float radius)
{
    const float d = std::min({ 2 * radius, r.Width, r.Height });
    if (d < 1) { path.AddRectangle(r); return; }
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
}

// The border is inside of the rectangle: the outer shape in its colour, the inner one in that of the background
void Painter::box(HDC dc, const RECT &r, const Look &look) const
{
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(look.radius ? Gdiplus::SmoothingModeAntiAlias : Gdiplus::SmoothingModeNone);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    const int width = look.border > 0 ? std::max(px(look.border), 1) : 0;
    Gdiplus::RectF outer(float(r.left), float(r.top), float(r.right - r.left), float(r.bottom - r.top)), inner(outer);
    inner.Inflate(float(-width), float(-width));
    if (width) {
        Gdiplus::GraphicsPath path;
        roundRect(path, outer, float(px(look.radius)));
        const Gdiplus::SolidBrush brush(plus(look.borderColor));
        g.FillPath(&brush, &path);
    }
    if (look.background.stops.empty()) return;
    Gdiplus::GraphicsPath path;
    roundRect(path, inner, float(std::max(px(look.radius) - width, 0)));
    const auto &stops = look.background.stops;
    if (look.background.kind != Fill::Linear || stops.size() < 2) {
        const Gdiplus::SolidBrush brush(plus(stops.back().second));
        g.FillPath(&brush, &path);
        return;
    }
    std::vector<Gdiplus::Color> colors;
    std::vector<float> places;
    for (const auto &s : stops) { colors.push_back(plus(s.second)); places.push_back(float(s.first)); }
    places.front() = 0; places.back() = 1;                  // GDI+ insists on it
    Gdiplus::LinearGradientBrush brush(Gdiplus::PointF(0, inner.Y - 1), Gdiplus::PointF(0, inner.GetBottom() + 1), colors.front(), colors.back());
    brush.SetInterpolationColors(colors.data(), places.data(), int(colors.size()));
    g.FillPath(&brush, &path);
}

void Painter::bevel(HDC dc, const RECT &r, bool sunken, bool thick) const
{
    const Color window = m_theme->style.palette("window");
    const COLORREF light = rgb(dark() ? mix(0xFFFFFF, window, 18) : 0xFFFFFF), shade = rgb(mix(0, window, dark() ? 45 : 40)), deep = rgb(mix(0, window, 72)), face = rgb(window);
    const int line = std::max(px(1), 1);
    auto edges = [&](RECT e, COLORREF upper, COLORREF lower) {
        for (int i = 0; i < line; i++, InflateRect(&e, -1, -1)) {       // one pixel after another: thick lines meet at 45 degrees
            fill(dc, { e.left, e.top, e.right - 1, e.top + 1 }, upper);
            fill(dc, { e.left, e.top, e.left + 1, e.bottom - 1 }, upper);
            fill(dc, { e.left, e.bottom - 1, e.right, e.bottom }, lower);
            fill(dc, { e.right - 1, e.top, e.right, e.bottom }, lower);
        }
    };
    if (!thick) { edges(r, sunken ? shade : light, sunken ? light : shade); return; }
    const RECT inner = { r.left + line, r.top + line, r.right - line, r.bottom - line };
    edges(r, sunken ? deep : light, sunken ? light : deep);
    edges(inner, sunken ? shade : face, sunken ? face : shade);
}

void Painter::button(HDC dc, const RECT &r, const std::wstring &label, const Part &part)
{
    const Look look = m_theme->style.look(part);
    fill(dc, r, palette("window"));
    RECT inside = r;
    const bool bit = part.role == "bit";
    if (bit) InflateRect(&inside, -px(1), -px(1));
    RECT letters = inside;
    if (look.background.kind == Fill::None) {               // the style "Windows": a pressed button moves
        bevel(dc, inside, part.pressed, true);
        if (part.pressed) OffsetRect(&letters, px(1), px(1));
        if (part.disabled) {
            OffsetRect(&letters, 1, 1);
            text(dc, letters, label, RGB(255, 255, 255), font(11, look.bold), DT_CENTER);
            OffsetRect(&letters, -1, -1);
        }
    } else {
        box(dc, inside, look);
    }
    text(dc, letters, label, rgb(look.color), font(11, look.bold), DT_CENTER);
}

void Painter::mark(HDC dc, const RECT &r, const std::wstring &label, Part part, bool round)
{
    const calc32::StyleSheet &style = m_theme->style;
    fill(dc, r, palette("window"));
    const std::string element = round ? "QRadioButton" : "QCheckBox";
    part.element = element + "::indicator";
    const Look look = style.look(part);
    const int size = px(13), top = (r.top + r.bottom - size) / 2;
    const bool themed = look.background.kind != Fill::None;
    const Color text = style.palette("text"), window = style.palette("window"), base = style.palette("base");
    const Color border = themed ? look.borderColor : mix(text, window, 45);
    const Color back   = themed ? look.background.stops.back().second : part.pressed || part.disabled ? window : base;
    const Color sign   = themed ? look.background.stops.front().second : part.disabled ? style.palette("disabled-text") : text;
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        const float line = float(std::max(px(1), 1));
        const Gdiplus::RectF outer(float(r.left), float(top), float(size), float(size));
        auto shape = [&](float inset, Color color) {
            Gdiplus::RectF f(outer);
            f.Inflate(-inset, -inset);
            const Gdiplus::SolidBrush brush(plus(color));
            if (round) { g.FillEllipse(&brush, f); return; }
            Gdiplus::GraphicsPath path;
            roundRect(path, f, themed ? std::max(float(px(look.radius)) - inset, 0.f) : 0);
            g.FillPath(&brush, &path);
        };
        shape(0, border);
        shape(line, round || !part.checked ? back : themed ? sign : back);
        if (part.checked && round) shape(float(size) * 0.28f, sign);
        if (part.checked && !round) {
            const Color hook = themed ? style.palette("highlighted-text") : sign;
            Gdiplus::Pen pen(plus(hook), float(size) * 0.14f);
            const Gdiplus::PointF points[] = { { outer.X + size * 0.24f, outer.Y + size * 0.52f }, { outer.X + size * 0.43f, outer.Y + size * 0.71f }, { outer.X + size * 0.77f, outer.Y + size * 0.29f } };
            g.DrawLines(&pen, points, 3);
        }
    }
    part.element = element;
    RECT letters = { r.left + size + px(6), r.top, r.right, r.bottom };
    this->text(dc, letters, label, rgb(style.look(part).color), font(), DT_LEFT);
}

COLORREF Painter::frame(HDC dc, const RECT &r, Frame kind) const
{
    const Look look = m_theme->style.look({ "QFrame", kind == Field ? "field" : kind == Box ? "group" : "indicator" });
    const COLORREF back = kind == Field ? fieldBackground() : palette("window");
    fill(dc, r, back);
    if (look.border >= 0) {
        const int line = std::max(px(look.border), 1);
        fill(dc, r, rgb(look.borderColor));
        fill(dc, { r.left + line, r.top + line, r.right - line, r.bottom - line }, back);
        return back;
    }
    bevel(dc, r, true, false);
    if (kind == Box) {                                      // a groove: a sunken frame and a raised one inside
        const int line = std::max(px(1), 1);
        bevel(dc, { r.left + line, r.top + line, r.right - line, r.bottom - line }, false, false);
    }
    return back;
}

COLORREF Painter::fieldBackground() const
{
    const Look look = m_theme->style.look({ "QFrame", "field" });
    return look.background.kind == Fill::Plain ? rgb(look.background.stops[0].second) : palette("base");
}

COLORREF Painter::pale(bool selected) const
{
    const calc32::StyleSheet &style = m_theme->style;
    return rgb(mix(style.palette(selected ? "highlighted-text" : "text"), style.palette(selected ? "highlight" : "base"), 70));
}

COLORREF Painter::comboBackground() const
{
    const Look look = m_theme->style.look({ "QComboBox" });
    return look.background.kind == Fill::Plain ? rgb(look.background.stops[0].second) : palette("base");
}

void Painter::combo(HDC dc, const RECT &r, const std::wstring &label, bool hover)
{
    Part part { "QComboBox" };
    part.hover = hover;
    const Look look = m_theme->style.look(part);
    const int side = px(18);
    Color arrow = m_theme->style.palette("text");
    if (look.background.kind == Fill::None) {
        fill(dc, r, comboBackground());
        bevel(dc, r, true, false);
        const int line = std::max(px(1), 1);
        const RECT key = { r.right - side, r.top + line, r.right - line, r.bottom - line };
        fill(dc, key, palette("window"));
        bevel(dc, key, false, false);
    } else {
        box(dc, r, look);
        const Look triangle = m_theme->style.look({ "QComboBox::down-arrow" });
        if (triangle.border > 0) arrow = triangle.borderColor;
    }
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const float x = r.right - side / 2.f, y = (r.top + r.bottom) / 2.f, w = float(4 * m_scale);
        const Gdiplus::PointF points[] = { { x - w, y - w / 2 }, { x + w, y - w / 2 }, { x, y + w / 2 } };
        const Gdiplus::SolidBrush brush(plus(arrow));
        g.FillPolygon(&brush, points, 3);
    }
    const RECT letters = { r.left + px(6), r.top, r.right - side - px(2), r.bottom };
    text(dc, letters, label, rgb(look.color), font(), DT_LEFT | DT_END_ELLIPSIS);
}

// ---------- menus ----------

static const int MENU_LEFT = 24, MENU_RIGHT = 20;           // for the mark and for the arrow of a submenu

// "&Copy\tCtrl+C"
static std::pair<std::wstring, std::wstring> halves(const std::wstring &text)
{
    const size_t tab = text.find(L'\t');
    return { text.substr(0, tab), tab == std::wstring::npos ? L"" : text.substr(tab + 1) };
}

SIZE Painter::menuItemSize(const std::wstring &text, bool bar)
{
    if (text.empty()) return { 0, px(7) };
    const HFONT letters = bar ? barFont() : font();
    HDC dc = GetDC(nullptr);
    const HGDIOBJ old = SelectObject(dc, letters);
    const auto parts = halves(text);
    RECT name {}, keys {};
    DrawTextW(dc, parts.first.c_str(), -1, &name, DT_CALCRECT | DT_SINGLELINE);
    DrawTextW(dc, parts.second.c_str(), -1, &keys, DT_CALCRECT | DT_SINGLELINE);
    SelectObject(dc, old);
    ReleaseDC(nullptr, dc);
    if (bar) return { name.right, m_barHeight };                // Windows adds a margin on both sides
    return { px(MENU_LEFT + MENU_RIGHT) + name.right + (parts.second.empty() ? 0 : px(20) + keys.right), px(21) };
}

void Painter::menuItem(HDC dc, const RECT &r, const std::wstring &label, const MenuLook &look)
{
    const calc32::StyleSheet &style = m_theme->style;
    const Color back = style.palette(look.selected && !label.empty() ? "highlight" : look.bar ? "window" : "base");
    const Color color = style.palette(look.disabled ? "disabled-text" : look.selected ? "highlighted-text" : "text");
    fill(dc, r, rgb(back));
    if (label.empty()) {
        const int y = (r.top + r.bottom) / 2;
        fill(dc, { r.left + px(4), y, r.right - px(4), y + std::max(px(1), 1) }, rgb(mix(style.palette("text"), back, 20)));
        return;
    }
    const auto parts = halves(label);
    const HGDIOBJ old = SelectObject(dc, look.bar ? barFont() : font());
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, rgb(color));
    const UINT format = DT_SINGLELINE | DT_VCENTER | (look.hidePrefix ? DT_HIDEPREFIX : 0);
    RECT letters = r;
    if (look.bar) {
        DrawTextW(dc, parts.first.c_str(), -1, &letters, format | DT_CENTER);
    } else {
        letters.left += px(MENU_LEFT);
        letters.right -= px(MENU_RIGHT);
        DrawTextW(dc, parts.first.c_str(), -1, &letters, format | DT_LEFT);
        DrawTextW(dc, parts.second.c_str(), -1, &letters, format | DT_RIGHT);
    }
    SelectObject(dc, old);

    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    const Gdiplus::SolidBrush brush(plus(color));
    const float u = float(m_scale), y = (r.top + r.bottom) / 2.f, x = r.left + 12 * u;
    if (look.checked && look.bullet) {
        g.FillEllipse(&brush, x - 3 * u, y - 3 * u, 6 * u, 6 * u);
    } else if (look.checked) {
        Gdiplus::Pen pen(plus(color), 1.7f * u);
        const Gdiplus::PointF points[] = { { x - 4 * u, y }, { x - 1 * u, y + 3 * u }, { x + 4 * u, y - 3.5f * u } };
        g.DrawLines(&pen, points, 3);
    }
    if (look.submenu) {
        const float right = r.right - 8 * u;
        const Gdiplus::PointF points[] = { { right - 3 * u, y - 4 * u }, { right - 3 * u, y + 4 * u }, { right + 1 * u, y } };
        g.FillPolygon(&brush, points, 3);
    }
}

// The same picture as in the Qt frontend
void Painter::broom(HDC dc, const RECT &r, const Part &part) const
{
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    const Color color = m_theme->style.palette("text");
    auto rounded = [&g](float x, float y, float w, float h, float radius, const Gdiplus::Brush &brush) {
        Gdiplus::GraphicsPath path;
        roundRect(path, { x, y, w, h }, radius);
        g.FillPath(&brush, &path);
    };
    const float w = float(r.right - r.left), h = float(r.bottom - r.top);
    if (part.hover && !part.disabled) rounded(float(r.left), float(r.top), w, h, float(px(3)), Gdiplus::SolidBrush(plus(color, part.pressed ? 64 : 30)));
    const Gdiplus::SolidBrush brush(plus(color, part.disabled ? 90 : 255));
    const float unit = std::min(w, h) / 18.5f;              // the turned broom is almost 16 units high and wide
    g.TranslateTransform(r.left + w / 2, r.top + h / 2);
    g.ScaleTransform(unit, unit);
    g.TranslateTransform(1, -0.8f);                         // its middle
    g.RotateTransform(40);
    rounded(-0.8f, -8.5f, 1.6f, 7.7f, 0.8f, brush);         // handle
    rounded(-2.7f, -1.2f, 5.4f, 2, 0.6f, brush);            // binding
    for (int i = -1; i <= 1; i++) {                         // bristles
        const Gdiplus::PointF points[] = { { i * 1.8f - 0.75f, 1.6f }, { i * 1.8f + 0.75f, 1.6f }, { i * 3.1f + 1.3f, 7.5f }, { i * 3.1f - 1.3f, 7.5f } };
        g.FillPolygon(&brush, points, 4);
    }
}
