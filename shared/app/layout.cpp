#include "layout.h"
#include "constants.h"
#include "themes.h"
#include "calc_core.h"
#include <algorithm>
#include <cmath>

namespace {
enum ItemKind { BUTTON, RADIO, CHECK, GROUP, LTEXT, CTEXT, RTEXT, COMBO, LIST };
enum MenuKind { MENU_POPUP, MENU_ITEM, MENU_SEP };
struct Item     { ItemKind kind; int id; const char *text; int x, y, w, h; };
struct MenuItem { MenuKind kind; const char *text; int id; };
struct Str      { int id; const char *text; };
struct Dialog   { const Item *items; int count; int w, h; const char *caption; };
struct Lang {
    Dialog layout[3];                           // same order as LAYOUT_*
    Dialog stat;
    const MenuItem *menuDec;  int menuDecCount;
    const MenuItem *menuInt;  int menuIntCount;
    const MenuItem *menuStd;  int menuStdCount;
    const Str *strings;       int stringCount;
};
#include "resources.inc"

const Lang &lang(bool russian) { return russian ? lang_ru : lang_en; }

// Win32 dialog units for the "MS Shell Dlg" 8pt font: 4 x 8 units = 6 x 13 pixels
// Everything is 10% larger: Linux fonts are wider than Tahoma, which the layout was made for
const double SCALE = 1.1;
int dx(int v) { return int(std::lround(v * SCALE * 6 / 4.0)); }
int dy(int v) { return int(std::lround(v * SCALE * 13 / 8.0)); }
// The display is taller than in ReactOS: everything below is shifted down
const int DISPLAY_EXTRA = 15;
const int HISTORY_WIDTH = 296;                                      // 32 digits, the sign and an exponent fit on one line
const int EXPRESSION_HEIGHT = 16;

calc32::Role role(int rgb)
{
    switch (rgb) {
    case 0xFF0000: return calc32::Role::Red;
    case 0x0000FF: return calc32::Role::Blue;
    case 0xFF00FF: return calc32::Role::Purple;
    default:       return calc32::Role::Plain;
    }
}

// Radio buttons and check boxes extend to their right neighbour or to the group frame
int rightEdge(const Dialog &d, const Item &a)
{
    int right = d.w;
    for (int i = 0; i < d.count; i++) {
        const Item &b = d.items[i];
        const bool inside = b.kind == GROUP && a.x >= b.x && a.x < b.x + b.w && a.y >= b.y && a.y < b.y + b.h;
        if (inside) right = std::min(right, b.x + b.w - 1);
        const bool sameSet = core_visible(a.id) == core_visible(b.id);      // degrees and bytes replace each other
        if (b.kind == a.kind && b.y == a.y && b.x > a.x && sameSet) right = std::min(right, b.x);
    }
    return dx(right);
}

calc32::Menu item(int id, const std::string &text)
{
    const bool checkable = id != IDM_EDIT_COPY && id != IDM_EDIT_PASTE && id != IDM_HELP_ABOUT;
    return { id, text, checkable, false, {} };
}

calc32::Menu separator() { return { 0, "", false, false, {} }; }

std::vector<calc32::Menu> displayMenu(bool russian)
{
    std::vector<calc32::Menu> menu;
    for (int i = 0; i < lang(russian).menuStdCount; i++) {
        const MenuItem &m = lang(russian).menuStd[i];
        if (m.id == IDM_EDIT_COPY || m.id == IDM_EDIT_PASTE) menu.push_back(item(m.id, m.text));
    }
    return menu;
}

calc32::Control control(const Dialog &d, const Item &i, bool russian)
{
    using calc32::Kind;
    calc32::Control c = { i.id, Kind::Label, i.text, { dx(i.x), dy(i.y), dx(i.w), dy(i.h) }, calc32::Role::Plain, {} };
    switch (i.kind) {
    case BUTTON: c.kind = Kind::Button; c.role = role(core_color(i.id)); break;
    case RADIO:  c.kind = Kind::Radio;  c.rect.w = rightEdge(d, i) - c.rect.x; break;
    case CHECK:  c.kind = Kind::Check;  c.rect.w = rightEdge(d, i) - c.rect.x; break;
    case GROUP:  c.kind = Kind::Frame;  c.rect.y += dy(4); c.rect.h -= dy(4); break;    // a GROUPBOX draws its frame below the top edge
    case LTEXT:  c.rect.w = dx(140); c.rect.y -= 2; c.rect.h += 4; break;               // room for the font of a desktop
    case CTEXT:  c.kind = Kind::Indicator; break;
    case RTEXT:  c.kind = Kind::Display; c.menu = displayMenu(russian); break;
    case COMBO:  c.kind = Kind::Combo;  c.rect.h = dy(13); break;                       // the .rc height includes the open list
    case LIST:   c.kind = Kind::List;   break;
    }
    return c;
}

calc32::Page page(const Dialog &d, const char *title, bool russian)
{
    calc32::Page p = { title, dx(d.w), dy(d.h), {} };
    for (int i = 0; i < d.count; i++) p.controls.push_back(control(d, d.items[i], russian));
    return p;
}

calc32::Menu themeMenu(bool russian)
{
    calc32::Menu menu = { 0, russian ? "&Тема" : "&Theme", false, true, {} };
    for (int i = 0; i < calc32::themeCount; i++)
        menu.items.push_back(item(calc32::IDM_THEME_FIRST + i, calc32::themeTitle(i, russian)));
    return menu;
}

calc32::Menu languageMenu(bool russian)
{
    // each language is named in itself, so that it can be found from any other
    const char *const titles[] = { russian ? "Как в системе" : "Same as system", "Русский", "English" };
    calc32::Menu menu = { 0, russian ? "&Язык" : "&Language", false, true, {} };
    for (int i = 0; i < 3; i++) menu.items.push_back(item(calc32::IDM_LANGUAGE_FIRST + i, titles[i]));
    return menu;
}

calc32::Menu scaleMenu(bool russian)
{
    calc32::Menu menu = { 0, russian ? "&Масштаб" : "&Scale", false, true, {} };
    for (int i = 0; i < calc32::scaleCount; i++)
        menu.items.push_back(item(calc32::IDM_SCALE_FIRST + i, std::to_string(calc32::scales[i]) + "%"));
    return menu;
}
} // namespace

namespace calc32 {

int scaleFromKey(const std::string &key)
{
    for (int i = 0; i < scaleCount; i++)
        if (key == std::to_string(scales[i])) return i;
    return 0;
}

// The bits: between the display and everything else, which moves down; the highest one first, with a small space after four of them, which are one digit in Hex.
// To the right of every byte is the number of its lowest bit
static void addBits(Page &p, bool russian)
{
    const int left = 8, w = 13, h = 16, space = 3, number = 17, step = h + 2, byte = 8 * w + space + number;
    const int inRow = p.width >= 2 * left + 4 * byte ? 4 : 2;       // bytes
    const int apart = (p.width - 2 * left - inRow * byte) / (inRow - 1), down = 8 / inRow * step + 4;
    int top = 0;
    for (Control &c : p.controls)
        if (c.kind == Kind::Display) top = c.rect.y + c.rect.h + 6;
        else                         c.rect.y += down;
    for (int n = 63; n >= 0; n--) {
        const int before = 63 - n, y = top + before / 8 / inRow * step;
        const int x = left + before / 8 % inRow * (byte + apart) + before % 8 * w + (before % 8 < 4 ? 0 : space);
        const std::string tip = (russian ? "Бит " : "Bit ") + std::to_string(n) + " = " + std::to_string(1ULL << n);
        p.controls.push_back({ IDC_BIT_FIRST + n, Kind::Bit, tip, { x, y, w, h }, Role::Plain, {} });
        if (n % 8 == 0)
            p.controls.push_back({ IDC_STATIC, Kind::Label, std::to_string(n), { x + w + 3, y, number - 3, h }, Role::Faint, {} });
    }
    p.height += down;
}

// The history: to the right of everything else, which stays where it was
static void addHistory(Page &p, bool russian)
{
    const auto display = std::find_if(p.controls.begin(), p.controls.end(), [](const Control &c) { return c.kind == Kind::Display; });
    int bottom = 0;                                                 // of the lowest button
    for (const Control &c : p.controls)
        if (c.kind == Kind::Button) bottom = std::max(bottom, c.rect.y + c.rect.h);
    const int x = p.width, y = display->rect.y, w = HISTORY_WIDTH - display->rect.x, broom = 22, bar = 18;
    p.controls.push_back({ IDC_LIST_HISTORY, Kind::History, "", { x, y, w, bottom - y }, Role::Plain, { displayMenu(russian).front() } });       // Copy
    p.controls.push_back({ IDC_BUTTON_CLEAR_HISTORY, Kind::Broom, russian ? "Очистить журнал" : "Clear history",
                           { x + w - bar - broom, bottom - broom - 2, broom, broom }, Role::Plain, {} });
    p.width += HISTORY_WIDTH;
}

Page mainPage(int layout, bool russian, bool history, bool expression, bool bits)
{
    Page p = page(lang(russian).layout[layout], "Calc32", russian);
    const int extra = DISPLAY_EXTRA + (expression ? EXPRESSION_HEIGHT : 0);
    p.height += extra;
    for (Control &c : p.controls) {
        (c.kind == Kind::Display ? c.rect.h : c.rect.y) += extra;
        c.expression = c.kind == Kind::Display && expression;
    }
    if (bits) addBits(p, russian);
    if (history) addHistory(p, russian);
    return p;
}

Page statisticsPage(bool russian)
{
    const Dialog &d = lang(russian).stat;
    return page(d, d.caption, russian);
}

static Menu constantsMenu(bool russian)
{
    Menu menu { 0, russian ? "&Константы" : "&Constants", false, false, {} };
    for (int i = 0; i < constantCount; i++) {
        const Constant &c = constants[i];
        const std::string name = russian ? c.russian : c.english;
        if (!c.symbol) menu.items.push_back({ 0, name, false, false, {} });
        else           menu.items.back().items.push_back({ IDM_CONSTANT_FIRST + i, name + " (" + c.symbol + ")", false, false, {} });
    }
    return menu;
}

std::vector<Menu> menuBar(int layout, bool decimal, bool russian)
{
    const Lang &l = lang(russian);
    const MenuItem *m; int n;
    if (layout != LAYOUT_SCIENTIFIC) { m = l.menuStd; n = l.menuStdCount; }
    else if (decimal)                { m = l.menuDec; n = l.menuDecCount; }
    else                             { m = l.menuInt; n = l.menuIntCount; }

    std::vector<Menu> bar;
    for (int i = 0; i < n; i++) {
        if (m[i].kind == MENU_POPUP)   { bar.push_back({ 0, m[i].text, false, false, {} }); continue; }
        if (m[i].id == IDM_HELP_HELP)  { i++; continue; }           // there is no help file (skip its separator too)
        std::vector<Menu> &items = bar.back().items;
        items.push_back(m[i].kind == MENU_SEP ? separator() : item(m[i].id, m[i].text));
    }
    if (layout == LAYOUT_SCIENTIFIC) bar.insert(bar.end() - 1, constantsMenu(russian));    // like the pi button; others are too narrow
    // Not in View: that menu is almost as tall as the window. Wayland moves a menu that does not fit on the screen,
    // and Qt then loses the mouse
    bar.insert(bar.end() - 1, { 0, russian ? "П&араметры" : "&Options", false, false,
                                { themeMenu(russian), languageMenu(russian), scaleMenu(russian),
                                  separator(), item(IDM_HISTORY, russian ? "&Журнал\tCtrl+H" : "&History\tCtrl+H"),
                                  item(IDM_EXPRESSION, russian ? "&Строка выражения\tCtrl+E" : "&Expression line\tCtrl+E"),
                                  item(IDM_BITS, russian ? "&Биты числа\tCtrl+B" : "&Bits of the number\tCtrl+B") } });
    return bar;
}

std::string resourceText(int ids, bool russian)
{
    const Lang &l = lang(russian);
    for (int i = 0; i < l.stringCount; i++)
        if (l.strings[i].id == ids) return l.strings[i].text;
    return {};
}

std::string aboutText(bool russian)
{
    return russian
        ? "Классический калькулятор в стиле Windows XP\n\n"
          "Основан на ReactOS Calc, © Carlo Bramini.\n"
          "Точная арифметика: Ratpack, © Microsoft, лицензия MIT.\n"
          "Лицензия GNU LGPL 2.1 или новее. %1.\n\n"
          "Не связан с Microsoft и ReactOS и не одобрен ими."
        : "Classic calculator in the style of Windows XP\n\n"
          "Based on ReactOS Calc, © Carlo Bramini.\n"
          "Arithmetic: Ratpack, © Microsoft, MIT License.\n"
          "GNU LGPL 2.1 or later. %1.\n\n"
          "Not affiliated with or endorsed by Microsoft or ReactOS.";
}

} // namespace calc32
