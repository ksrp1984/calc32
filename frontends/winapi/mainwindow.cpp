#include "mainwindow.h"
#include "layout.h"
#include "system.h"
#include "calc_core.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cstdio>

using calc32::Control;
using calc32::ItemState;
using calc32::Kind;
using calc32::Part;

static const int DISPLAY_FONT = 19, DISPLAY_FONT_MIN = 6, EXPRESSION = 18;      // pixels at 100%; EXPRESSION: its height with the thin line below it
static const int STACK_LINE = 19, STACK_FONT = 15, STACK_NAME = 18;                    // LAYOUT_RPN: the lines above the number, and the width of a name
static const UINT WM_COMMAND_LATER = WM_APP + 1, WM_CHOOSE_LATER = WM_APP + 2;  // a command can delete the control that it comes from

static void deleteMenu(HMENU menu)                          // with the brushes
{
    struct Brushes {
        static void remove(HMENU m)
        {
            MENUINFO info {};
            info.cbSize = sizeof info;
            info.fMask = MIM_BACKGROUND;
            if (GetMenuInfo(m, &info) && info.hbrBack) DeleteObject(info.hbrBack);
            for (int i = 0; i < GetMenuItemCount(m); i++) if (HMENU sub = GetSubMenu(m, i)) remove(sub);
        }
    };
    Brushes::remove(menu);
    DestroyMenu(menu);
}

static bool visible(const calc32::State &state, int id)
{
    const auto s = state.find(id);
    return s == state.end() || s->second.visible;
}

MainWindow::MainWindow(int percent) : m_percent(percent)
{
    const INITCOMMONCONTROLSEX classes { sizeof classes, ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&classes);
    m_painter.set(::themes().front(), 1);
    create(m_main, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, 0, nullptr);
    rescale(int(GetDpiForWindow(m_main.window)));
}

MainWindow::~MainWindow()
{
    m_events = nullptr;
    closeStatistics();
    destroyControls(m_main);
    if (HMENU bar = GetMenu(m_main.window)) { SetMenu(m_main.window, nullptr); deleteMenu(bar); }
    DestroyWindow(m_main.window);
}

void MainWindow::create(FormWindow &form, DWORD style, DWORD extended, HWND owner)
{
    static const ATOM type = [] {
        WNDCLASSW c {};
        c.lpfnWndProc = formProc;
        c.hInstance = GetModuleHandleW(nullptr);
        c.hIcon = LoadIconW(c.hInstance, MAKEINTRESOURCEW(1));
        c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        c.lpszClassName = L"Calc32";
        return RegisterClassW(&c);
    }();
    form.window = CreateWindowExW(extended, LPCWSTR(ULONG_PTR(type)), L"Calc32", style, CW_USEDEFAULT, CW_USEDEFAULT, 200, 200, owner, nullptr, GetModuleHandleW(nullptr), this);
}

HWND MainWindow::control(int id) const
{
    for (const FormWindow *form : { &m_main, &m_stat }) {
        const auto found = form->controls.find(id);
        if (found != form->controls.end()) return found->second;
    }
    return nullptr;
}

const Control *MainWindow::find(const FormWindow &form, int id) const
{
    for (const Control &c : form.page.controls) if (c.id == id) return &c;
    return nullptr;
}

RECT MainWindow::scaled(const calc32::Rect &r) const
{
    return { m_painter.px(r.x), m_painter.px(r.y), m_painter.px(r.x + r.w), m_painter.px(r.y + r.h) };
}

// ---------- theme and scale ----------

std::vector<calc32::Theme> MainWindow::themes() const
{
    std::vector<calc32::Theme> list;
    for (const Theme &t : ::themes()) list.push_back({ t.key, t.style.name() });
    return list;
}

static void darkTitle(HWND window, bool dark)
{
    const BOOL value = dark;
    DwmSetWindowAttribute(window, 20, &value, sizeof value);        // DWMWA_USE_IMMERSIVE_DARK_MODE; the first versions of Windows 10 ignore it
}

void MainWindow::setTheme(const std::string &key)
{
    const Theme *theme = &::themes().front();
    for (const Theme &t : ::themes()) if (t.key == key) theme = &t;
    m_painter.set(*theme, m_scale);
    for (FormWindow *form : { &m_main, &m_stat }) if (form->window) { darkTitle(form->window, m_painter.dark()); layOut(*form); }
    if (HMENU bar = GetMenu(m_main.window)) { colourMenu(bar, "window"); DrawMenuBar(m_main.window); }
}

void MainWindow::rescale(int dpi)
{
    m_dpi = dpi;
    m_scale = m_percent / 100.0 * dpi / 96;
    HDC screen = GetDC(nullptr);
    m_painter.setBarHeight(MulDiv(GetSystemMetrics(SM_CYMENUSIZE), dpi, GetDeviceCaps(screen, LOGPIXELSY)));
    ReleaseDC(nullptr, screen);
    m_painter.set(m_painter.theme(), m_scale);
    if (m_menu.empty()) return;                             // not shown yet
    buildMenu(std::vector<calc32::Menu>(m_menu));           // the size of its items is asked only once; places the controls, too
    if (m_stat.window) layOut(m_stat);
}

// ---------- controls ----------

void MainWindow::createControls(FormWindow &form)
{
    for (const Control &c : form.page.controls) {
        const wchar_t *type = nullptr;
        DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS;
        switch (c.kind) {
        case Kind::Button: case Kind::Radio: case Kind::Check: case Kind::Bit: type = L"BUTTON"; style |= BS_OWNERDRAW; break;
        case Kind::Display: type = L"EDIT"; style |= ES_RIGHT | ES_READONLY | ES_NOHIDESEL | ES_AUTOHSCROLL; break;
        case Kind::Combo:   type = L"COMBOBOX"; style |= CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL; break;
        case Kind::List:    type = L"LISTBOX"; style |= LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | LBS_HASSTRINGS | WS_VSCROLL; break;
        case Kind::History: {
            m_history = std::make_unique<HistoryView>(form.window, m_painter);
            form.controls[c.id] = m_history->window();
            // only one of them is highlighted
            m_history->chosen = [this] { SendMessageW(control(IDC_TEXT_OUTPUT), EM_SETSEL, 0, 0); };
            m_history->opened = [this, id = c.id](int row) { PostMessageW(m_main.window, WM_CHOOSE_LATER, WPARAM(id), row); };
            const std::vector<calc32::Menu> menu = c.menu;
            m_history->menu = [this, menu](POINT p) { contextMenu(menu, p); };
            continue;
        }
        case Kind::Frame: case Kind::Label: case Kind::Indicator: case Kind::Broom: continue;       // the broom: addBroom
        }
        HWND w = CreateWindowExW(0, type, wide(c.text).c_str(), style, 0, 0, 10, 10, form.window, HMENU(INT_PTR(c.id)), GetModuleHandleW(nullptr), nullptr);
        form.controls[c.id] = w;
        SetWindowSubclass(w, controlProc, 1, DWORD_PTR(this));
        if (c.kind == Kind::Bit) tip(form.window, w, wide(c.text));
    }
}

void MainWindow::destroyControls(FormWindow &form)
{
    m_hot = nullptr;
    if (&form == &m_main) {
        for (const auto &f : m_flashing) KillTimer(m_main.window, f.first);
        m_flashing.clear();
        if (m_tips) DestroyWindow(m_tips);
        m_tips = nullptr;
    }
    for (const auto &c : form.controls) DestroyWindow(c.second);
    form.controls.clear();
    if (&form == &m_main) m_history.reset();
}

void MainWindow::tip(HWND window, HWND control, const std::wstring &text, const RECT *place)
{
    if (!m_tips) {
        m_tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, m_main.window, nullptr, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(m_tips, TTM_SETMAXTIPWIDTH, 0, m_painter.px(500));     // long ones are wrapped
    }
    TOOLINFOW info {};
    info.cbSize = TTTOOLINFOW_V1_SIZE;                      // also without the newer controls
    info.uFlags = TTF_SUBCLASS | (control ? TTF_IDISHWND : 0);
    info.hwnd = window;
    info.uId = control ? UINT_PTR(control) : 1;
    if (place) info.rect = *place;
    info.lpszText = const_cast<wchar_t *>(text.c_str());
    SendMessageW(m_tips, TTM_DELTOOLW, 0, LPARAM(&info));
    if (!text.empty()) SendMessageW(m_tips, TTM_ADDTOOLW, 0, LPARAM(&info));
}

void MainWindow::layOut(FormWindow &form)
{
    // the size of the frame depends on the monitor; a menu in two lines would take a part of the inside
    const int width = m_painter.px(form.page.width), height = m_painter.px(form.page.height);
    RECT outer, inner;
    for (int i = 0; i < 2; i++) {
        GetWindowRect(form.window, &outer);
        GetClientRect(form.window, &inner);
        const int w = width + (outer.right - outer.left) - inner.right, h = height + (outer.bottom - outer.top) - inner.bottom;
        if (inner.right != width || inner.bottom != height) SetWindowPos(form.window, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    const int line = std::max(m_painter.px(1), 1);
    for (const Control &c : form.page.controls) {
        const auto found = form.controls.find(c.id);
        if (found == form.controls.end()) continue;
        HWND w = found->second;
        RECT r = scaled(c.rect);
        if (c.kind == Kind::Display) { placeDisplay(); continue; }
        if (c.kind == Kind::History || c.kind == Kind::List) InflateRect(&r, -line, -line);         // the frame is drawn by the form
        SendMessageW(w, WM_SETFONT, WPARAM(m_painter.font()), FALSE);
        if (c.kind == Kind::Combo) {
            const int item = m_painter.px(17);
            SendMessageW(w, CB_SETITEMHEIGHT, WPARAM(-1), r.bottom - r.top - 6);        // Windows adds 3 pixels above and below
            SendMessageW(w, CB_SETITEMHEIGHT, 0, item);
            r.bottom += 16 * item;                                                      // with the open list
        }
        if (c.kind == Kind::List) SendMessageW(w, LB_SETITEMHEIGHT, 0, m_painter.px(15));
        SetWindowPos(w, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
    }
    if (&form == &m_main && m_history) m_history->layOut();
    RedrawWindow(form.window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME);
}

void MainWindow::buildForm(calc32::Form which, const calc32::Page &page)
{
    const bool statistics = which == calc32::Form::Statistics;
    FormWindow &form = statistics ? m_stat : m_main;
    if (statistics && !form.window) {
        create(form, WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, WS_EX_TOOLWINDOW, m_main.window);
        darkTitle(form.window, m_painter.dark());
    }
    const bool shown = IsWindowVisible(form.window);
    if (shown) SendMessageW(form.window, WM_SETREDRAW, FALSE, 0);
    destroyControls(form);
    form.page = page;
    form.state.clear();
    createControls(form);
    SetWindowTextW(form.window, wide(page.title).c_str());
    if (shown) SendMessageW(form.window, WM_SETREDRAW, TRUE, 0);
    layOut(form);
    if (!statistics) { focusKeys(); return; }

    // to the right of the main window, but not outside the screen
    RECT main, own;
    GetWindowRect(m_main.window, &main);
    GetWindowRect(form.window, &own);
    MONITORINFO monitor { sizeof monitor, {}, {}, 0 };
    GetMonitorInfoW(MonitorFromWindow(m_main.window, MONITOR_DEFAULTTONEAREST), &monitor);
    const int gap = m_painter.px(12);
    const LONG x = std::min(main.right + gap, monitor.rcWork.right - (own.right - own.left) - gap);
    SetWindowPos(form.window, HWND_TOP, x, main.top, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW | (IsWindowVisible(m_main.window) ? 0 : SWP_NOACTIVATE));
}

void MainWindow::closeStatistics()
{
    if (!m_stat.window) return;
    destroyControls(m_stat);
    const HWND window = m_stat.window;
    m_stat = {};                                            // this was not the user
    DestroyWindow(window);
}

void MainWindow::activateForm(calc32::Form form)
{
    const HWND window = form == calc32::Form::Main ? m_main.window : m_stat.window;
    if (window) SetActiveWindow(window);
}

void MainWindow::focusKeys()
{
    if (GetActiveWindow() == m_main.window) SetFocus(m_main.window);
}

// ---------- menus ----------

HMENU MainWindow::fillMenu(HMENU menu, const std::vector<calc32::Menu> &items, bool bar, bool exclusive, Items &kept)
{
    for (const calc32::Menu &m : items) {
        const bool popup = !m.items.empty();
        kept.push_back(std::make_unique<MenuItem>(MenuItem { wide(m.text), bar, exclusive, popup && !bar, false }));
        const UINT flags = MF_OWNERDRAW | (popup ? MF_POPUP : m.id ? 0 : MF_SEPARATOR);
        const auto *data = kept.back().get();
        AppendMenuW(menu, flags, popup ? UINT_PTR(fillMenu(CreatePopupMenu(), m.items, false, m.exclusive, kept)) : UINT_PTR(m.id), reinterpret_cast<LPCWSTR>(data));
    }
    return menu;
}

void MainWindow::colourMenu(HMENU menu, const char *key) const
{
    MENUINFO info {};
    info.cbSize = sizeof info;
    info.fMask = MIM_BACKGROUND;
    GetMenuInfo(menu, &info);
    const HBRUSH old = info.hbrBack;
    info.hbrBack = CreateSolidBrush(m_painter.palette(key));
    SetMenuInfo(menu, &info);
    if (old) DeleteObject(old);
    for (int i = 0; i < GetMenuItemCount(menu); i++) if (HMENU sub = GetSubMenu(menu, i)) colourMenu(sub, "base");
}

void MainWindow::buildMenu(const std::vector<calc32::Menu> &menu)
{
    const HMENU old = GetMenu(m_main.window);
    Items items;
    const HMENU bar = fillMenu(CreateMenu(), menu, true, false, items);
    addBroom(bar, items);
    colourMenu(bar, "window");
    m_menu = menu;
    SetMenu(m_main.window, bar);
    if (old) deleteMenu(old);
    m_menuItems = std::move(items);
    showMenuState();
    layOut(m_main);                                         // the first menu takes a part of the window
}

void MainWindow::showMenuState()
{
    const HMENU bar = GetMenu(m_main.window);
    for (const auto &s : m_state) {
        if (GetMenuState(bar, UINT(s.first), MF_BYCOMMAND) == UINT(-1)) continue;
        const UINT state = s.second.enabled ? MF_ENABLED : MF_GRAYED;
        const bool changed = UINT(EnableMenuItem(bar, UINT(s.first), MF_BYCOMMAND | state)) != state;
        CheckMenuItem(bar, UINT(s.first), MF_BYCOMMAND | (s.second.checked ? MF_CHECKED : MF_UNCHECKED));
        if (changed && s.first == calc32::IDC_BUTTON_CLEAR_HISTORY) DrawMenuBar(m_main.window);         // the only one that is always in sight
    }
}

void MainWindow::addBroom(HMENU bar, Items &kept)
{
    for (const Control &c : m_main.page.controls) {
        if (c.kind != Kind::Broom) continue;
        kept.push_back(std::make_unique<MenuItem>(MenuItem { L"", true, false, false, true }));
        AppendMenuW(bar, MF_OWNERDRAW | MF_RIGHTJUSTIFY, UINT_PTR(c.id), reinterpret_cast<LPCWSTR>(kept.back().get()));
    }
}

int MainWindow::broomMargin() const
{
    int right = 0;
    for (const Control &c : m_main.page.controls) right = std::max(right, c.rect.x + c.rect.w);
    return m_painter.px(m_main.page.width - right);
}

void MainWindow::drawBroom(const DRAWITEMSTRUCT &item)
{
    Canvas canvas(item.hDC, item.rcItem);
    m_painter.fill(canvas.dc(), item.rcItem, m_painter.palette("window"));
    Part part { "QPushButton" };
    part.hover = item.itemState & (ODS_SELECTED | ODS_HOTLIGHT);
    part.disabled = item.itemState & (ODS_GRAYED | ODS_DISABLED);
    RECT r = item.rcItem;
    r.right -= broomMargin();
    r.left = r.right - (r.bottom - r.top) - m_painter.px(4);
    m_painter.broom(canvas.dc(), r, part);
}

// Items of a menu have no tool tips, so we show it: when the mouse rests on the broom
void MainWindow::broomTip(UINT message)
{
    const HMENU bar = GetMenu(m_main.window);
    const int last = GetMenuItemCount(bar) - 1;
    POINT mouse;
    GetCursorPos(&mouse);
    const bool on = message != WM_NCMOUSELEAVE && message != WM_NCLBUTTONDOWN && last >= 0
        && GetMenuItemID(bar, last) == UINT(calc32::IDC_BUTTON_CLEAR_HISTORY) && MenuItemFromPoint(m_main.window, bar, mouse) == last;
    if (!on) {
        if (m_broomTip) DestroyWindow(m_broomTip);
        m_broomTip = nullptr;
    } else if (message == WM_NCMOUSEMOVE && !m_broomTip) {
        TRACKMOUSEEVENT track { sizeof track, TME_NONCLIENT | TME_HOVER | TME_LEAVE, m_main.window, HOVER_DEFAULT };
        TrackMouseEvent(&track);
    } else if (message == WM_NCMOUSEHOVER && !m_broomTip) {
        const Control *c = find(m_main, calc32::IDC_BUTTON_CLEAR_HISTORY);
        std::wstring text = wide(c ? c->text : std::string());
        m_broomTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0, 0, m_main.window, nullptr, GetModuleHandleW(nullptr), nullptr);
        TOOLINFOW info {};
        info.cbSize = TTTOOLINFOW_V1_SIZE;
        info.uFlags = TTF_TRACK | TTF_ABSOLUTE;
        info.hwnd = m_main.window;
        info.lpszText = &text[0];
        SendMessageW(m_broomTip, TTM_ADDTOOLW, 0, LPARAM(&info));
        SendMessageW(m_broomTip, TTM_TRACKPOSITION, 0, MAKELPARAM(mouse.x, mouse.y + GetSystemMetrics(SM_CYCURSOR) / 2 + 4));
        SendMessageW(m_broomTip, TTM_TRACKACTIVATE, TRUE, LPARAM(&info));
    }
}

void MainWindow::contextMenu(const std::vector<calc32::Menu> &items, POINT place)
{
    if (m_events) m_events->menuOpening();
    Items kept;
    const HMENU menu = fillMenu(CreatePopupMenu(), items, false, false, kept);
    colourMenu(menu, "base");
    for (const calc32::Menu &m : items) {
        const auto same = m_state.find(m.id);
        if (same != m_state.end() && !same->second.enabled) EnableMenuItem(menu, UINT(m.id), MF_BYCOMMAND | MF_GRAYED);
    }
    const int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, place.x, place.y, 0, m_main.window, nullptr);
    deleteMenu(menu);
    if (id) command(id);
}

RECT MainWindow::displayPlace() const
{
    const Control *c = find(m_main, IDC_TEXT_OUTPUT);
    RECT r = c ? scaled(c->rect) : RECT {};
    MapWindowPoints(m_main.window, nullptr, reinterpret_cast<POINT *>(&r), 2);
    return r;
}

// place: that of WM_CONTEXTMENU, -1 for the key of the keyboard
bool MainWindow::displayMenu(LPARAM place)
{
    const RECT r = displayPlace();
    POINT p = { GET_X_LPARAM(place), GET_Y_LPARAM(place) };
    if (place == -1)             p = { (r.left + r.right) / 2, r.bottom };
    else if (!PtInRect(&r, p)) return false;
    contextMenu(std::vector<calc32::Menu>(find(m_main, IDC_TEXT_OUTPUT)->menu), p);
    return true;
}

// ---------- state ----------

static bool same(const ItemState &a, const ItemState &b)
{
    return a.enabled == b.enabled && a.visible == b.visible && a.checked == b.checked && a.text == b.text && a.expression == b.expression && a.list == b.list && a.current == b.current;
}

void MainWindow::showState(const calc32::State &state)
{
    m_state = state;
    for (FormWindow *form : { &m_main, &m_stat }) {
        if (!form->window) continue;
        for (const Control &c : form->page.controls) {
            const auto now = state.find(c.id);
            if (c.id == IDC_STATIC || now == state.end()) continue;
            const auto before = form->state.find(c.id);
            const bool first = before == form->state.end();
            if (!first && same(before->second, now->second)) continue;
            const ItemState old = first ? ItemState() : before->second;
            form->state[c.id] = now->second;
            showControl(*form, c, now->second, old, first);
        }
    }
    showMenuState();
}

void MainWindow::showControl(FormWindow &form, const Control &c, const ItemState &now, const ItemState &before, bool first)
{
    const auto found = form.controls.find(c.id);
    if (found == form.controls.end()) {                     // drawn by the form
        const RECT r = scaled(c.rect);
        InvalidateRect(form.window, &r, FALSE);
        return;
    }
    HWND w = found->second;
    if (first || now.enabled != before.enabled) EnableWindow(w, now.enabled);
    if (first || now.visible != before.visible) ShowWindow(w, now.visible ? SW_SHOWNA : SW_HIDE);
    switch (c.kind) {
    case Kind::Display:
        if (first || now.text != before.text) setDisplay(now.text);
        if (first || now.expression != before.expression || now.list != before.list) { const RECT r = scaled(c.rect); InvalidateRect(form.window, &r, FALSE); }
        break;
    case Kind::History:
        m_history->setLines(now.list);
        break;
    case Kind::Combo:
        if (first || now.list != before.list) {
            SendMessageW(w, CB_RESETCONTENT, 0, 0);
            for (const std::string &s : now.list) SendMessageW(w, CB_ADDSTRING, 0, LPARAM(wide(s).c_str()));
        }
        SendMessageW(w, CB_SETCURSEL, WPARAM(now.current), 0);
        InvalidateRect(w, nullptr, FALSE);
        break;
    case Kind::List: {
        const LRESULT row = SendMessageW(w, LB_GETCURSEL, 0, 0);
        SendMessageW(w, WM_SETREDRAW, FALSE, 0);
        SendMessageW(w, LB_RESETCONTENT, 0, 0);
        for (const std::string &s : now.list) SendMessageW(w, LB_ADDSTRING, 0, LPARAM(wide(s).c_str()));
        if (now.list.size() == before.list.size()) SendMessageW(w, LB_SETCURSEL, WPARAM(row), 0);       // F-E; the selection stays
        SendMessageW(w, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(w, nullptr, TRUE);
        break;
    }
    default:
        if (first || now.text != before.text) SetWindowTextW(w, wide(now.text).c_str());
        InvalidateRect(w, nullptr, FALSE);
    }
}

void MainWindow::setDisplay(const std::string &text)
{
    HWND lcd = control(IDC_TEXT_OUTPUT);
    SetWindowTextW(lcd, wide(text).c_str());                // the old selection does not apply to the new number
    if (m_history) m_history->select(-1);
    placeDisplay();
}

void MainWindow::placeDisplay()
{
    HWND lcd = control(IDC_TEXT_OUTPUT);
    const Control *c = find(m_main, IDC_TEXT_OUTPUT);
    if (!lcd || !c) return;
    RECT r = scaled(c->rect);
    InflateRect(&r, -m_painter.px(5), -std::max(m_painter.px(1), 1));
    if (c->expression) r.top += m_painter.px(EXPRESSION);
    if (c->stack)      r.top += CORE_STACK * m_painter.px(STACK_LINE) + m_painter.px(2);
    std::wstring text(size_t(GetWindowTextLengthW(lcd)) + 1, L'\0');
    text.resize(size_t(GetWindowTextW(lcd, &text[0], int(text.size()))));

    Part part { "QLabel", "field" };
    part.number = true;
    const bool bold = m_painter.theme().style.look(part).bold;
    HDC dc = GetDC(lcd);
    const int saved = SaveDC(dc);
    TEXTMETRICW metrics {};
    int size = DISPLAY_FONT;
    for (;; size--) {
        SelectObject(dc, m_painter.font(size, bold));
        SIZE extent;
        GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &extent);
        GetTextMetricsW(dc, &metrics);
        if (extent.cx + m_painter.px(3) <= r.right - r.left || size == DISPLAY_FONT_MIN) break;
    }
    RestoreDC(dc, saved);
    ReleaseDC(lcd, dc);
    SendMessageW(lcd, WM_SETFONT, WPARAM(m_painter.font(size, bold)), FALSE);
    SendMessageW(lcd, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    SetWindowPos(lcd, nullptr, r.left, (r.top + r.bottom - metrics.tmHeight) / 2, r.right - r.left, metrics.tmHeight, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(lcd, nullptr, TRUE);
}

void MainWindow::flashButton(int id)
{
    HWND w = control(id);
    if (!w) return;
    SendMessageW(w, BM_SETSTATE, TRUE, 0);
    m_flashing[UINT_PTR(id)] = w;
    SetTimer(m_main.window, UINT_PTR(id), 100, nullptr);
}

std::string MainWindow::selectedText() const
{
    HWND lcd = control(IDC_TEXT_OUTPUT);
    DWORD from = 0, to = 0;
    SendMessageW(lcd, EM_GETSEL, WPARAM(&from), LPARAM(&to));
    std::wstring text(size_t(GetWindowTextLengthW(lcd)) + 1, L'\0');
    text.resize(size_t(GetWindowTextW(lcd, &text[0], int(text.size()))));
    if (to > from) return narrow(text.substr(from, to - from));
    return m_history ? narrow(m_history->selectedResult()) : std::string();
}

int MainWindow::selectedRow() const
{
    HWND list = control(IDC_LIST_STAT);
    return list ? int(SendMessageW(list, LB_GETCURSEL, 0, 0)) : -1;
}

// ---------- messages to the user ----------

static int dialog(HWND owner, const std::wstring &title, const std::wstring &heading, const std::wstring &text, const std::vector<std::wstring> &buttons)
{
    std::vector<TASKDIALOG_BUTTON> list;
    for (size_t i = 0; i < buttons.size(); i++) list.push_back({ int(100 + i), buttons[i].c_str() });
    TASKDIALOGCONFIG config {};
    config.cbSize = sizeof config;
    config.hwndParent = owner;
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    config.pszWindowTitle = title.c_str();
    config.pszMainInstruction = heading.empty() ? nullptr : heading.c_str();
    config.pszContent = text.c_str();
    config.cButtons = UINT(list.size());
    config.pButtons = list.empty() ? nullptr : list.data();
    if (list.empty()) config.dwCommonButtons = TDCBF_OK_BUTTON;
    int pressed = 0;
    TaskDialogIndirect(&config, &pressed, nullptr, nullptr);
    return pressed;
}

void MainWindow::showAbout(const std::string &name, const std::string &version, const std::string &text)
{
    dialog(m_main.window, wide(name), wide(name + " " + version), wide(text), {});
}

bool MainWindow::ask(const std::string &title, const std::string &text, const std::string &yes, const std::string &no)
{
    return dialog(m_main.window, wide(title), {}, wide(text), { wide(yes), wide(no) }) == 100;
}

// As if the window came to another monitor: everything stays, also the calculation
bool MainWindow::setScale(int percent)
{
    if (percent == m_percent) return true;
    m_percent = percent;
    rescale(m_dpi);
    MONITORINFO monitor { sizeof monitor, {}, {}, 0 };      // a larger window must not end outside the screen
    GetMonitorInfoW(MonitorFromWindow(m_main.window, MONITOR_DEFAULTTONEAREST), &monitor);
    const RECT &area = monitor.rcWork;
    RECT r;
    GetWindowRect(m_main.window, &r);
    const LONG x = std::max(std::min(r.left, area.right - (r.right - r.left)), area.left), y = std::max(std::min(r.top, area.bottom - (r.bottom - r.top)), area.top);
    if (x != r.left || y != r.top) SetWindowPos(m_main.window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return true;
}

// ---------- drawing ----------

std::wstring MainWindow::shownExpression(HDC dc)
{
    const Control *c = find(m_main, IDC_TEXT_OUTPUT);
    std::wstring text = wide(m_main.state[IDC_TEXT_OUTPUT].expression);
    const std::wstring all = text;
    const int width = m_painter.px(c->rect.w - 12);
    SelectObject(dc, m_painter.font(12));
    SIZE size;
    for (GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &size); size.cx > width && text.size() > 1; GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &size))
        text = L"…" + text.substr(text[0] == L'…' ? 2 : 1);
    RECT place = scaled(c->rect);
    place.bottom = place.top + m_painter.px(EXPRESSION);
    tip(m_main.window, nullptr, text == all ? L"" : all, &place);
    return text;
}

void MainWindow::paint(FormWindow &form, HDC dc)
{
    RECT all;
    GetClientRect(form.window, &all);
    m_painter.fill(dc, all, m_painter.palette("window"));
    const calc32::StyleSheet &style = m_painter.theme().style;
    auto color = [](calc32::Color c) { return RGB(c >> 16 & 255, c >> 8 & 255, c & 255); };
    for (const Control &c : form.page.controls)
        if (c.kind == Kind::Frame && visible(form.state, c.id)) m_painter.frame(dc, scaled(c.rect), Painter::Box);
    for (const Control &c : form.page.controls) {
        if (!visible(form.state, c.id)) continue;
        const RECT r = scaled(c.rect);
        const auto found = form.state.find(c.id);
        const std::wstring text = wide(found == form.state.end() ? c.text : found->second.text);
        switch (c.kind) {
        case Kind::Label: {
            const bool number = c.role == calc32::Role::BitNumber;
            m_painter.text(dc, r, text, color(style.look({ "QLabel", roleName(c.role) }).color), m_painter.font(number ? 10 : 11), DT_LEFT | DT_NOCLIP);
            break;
        }
        case Kind::Indicator:
            m_painter.frame(dc, r, Painter::Indicator);
            m_painter.text(dc, r, text, m_painter.palette("text"), m_painter.font(), DT_CENTER);
            break;
        case Kind::History:
        case Kind::List:
            m_painter.frame(dc, r, Painter::Field);
            break;
        case Kind::Display:
            m_painter.frame(dc, r, Painter::Field);
            if (c.expression) {
                const calc32::Look look = style.look({ "#expression" });
                const int line = std::max(m_painter.px(1), 1);
                RECT place = { r.left + m_painter.px(5), r.top + line, r.right - m_painter.px(5), r.top + line + m_painter.px(EXPRESSION - 1) };
                const std::wstring expression = shownExpression(dc);
                m_painter.text(dc, place, expression, color(look.color), m_painter.font(12), DT_RIGHT);
                m_painter.fill(dc, { place.left, place.bottom, place.right, place.bottom + line }, color(look.borderColor));
            }
            if (c.stack) drawStack(dc, { r.left + m_painter.px(5), r.top + m_painter.px(3), r.right - m_painter.px(5), r.bottom });
            break;
        default: break;
        }
    }
}

void MainWindow::drawStack(HDC dc, RECT line)
{
    line.bottom = line.top + m_painter.px(STACK_LINE);
    for (const std::string &text : m_main.state[IDC_TEXT_OUTPUT].list) {
        const size_t end = text.find('\n');
        const std::wstring number = wide(text.substr(end + 1));
        int size = STACK_FONT;
        for (; size > DISPLAY_FONT_MIN; size--) {               // a long one gets smaller, as on the display
            SelectObject(dc, m_painter.font(size));
            SIZE extent;
            GetTextExtentPoint32W(dc, number.c_str(), int(number.size()), &extent);
            if (extent.cx < line.right - line.left - m_painter.px(STACK_NAME)) break;
        }
        m_painter.text(dc, line, wide(text.substr(0, end)), m_painter.pale(false), m_painter.font(12), DT_LEFT);
        m_painter.text(dc, line, number, m_painter.palette("text"), m_painter.font(size), DT_RIGHT);
        OffsetRect(&line, 0, line.bottom - line.top);
    }
}

void MainWindow::drawControl(FormWindow &form, const DRAWITEMSTRUCT &item)
{
    const Control *c = find(form, int(item.CtlID));
    if (!c) return;
    const ItemState &state = form.state[c->id];
    Part part { "QPushButton", c->kind == Kind::Bit ? "bit" : roleName(c->role) };
    part.pressed = item.itemState & ODS_SELECTED;
    part.disabled = item.itemState & ODS_DISABLED;
    part.hover = m_hot == item.hwndItem;
    part.checked = state.checked;
    const std::wstring text = wide(state.text.empty() ? c->text : state.text);
    Canvas canvas(item.hDC, item.rcItem);
    if (c->kind == Kind::Radio || c->kind == Kind::Check)             m_painter.mark(canvas.dc(), item.rcItem, text, part, c->kind == Kind::Radio);
    else                                                              m_painter.button(canvas.dc(), item.rcItem, text, part);
}

void MainWindow::drawCombo(HWND box, HDC dc)
{
    const auto found = m_main.state.find(GetDlgCtrlID(box));
    const LRESULT row = SendMessageW(box, CB_GETCURSEL, 0, 0);
    std::wstring text;
    if (found != m_main.state.end() && row >= 0 && size_t(row) < found->second.list.size()) text = wide(found->second.list[size_t(row)]);
    RECT r;
    GetClientRect(box, &r);
    m_painter.combo(dc, r, text, m_hot == box);
}

// ---------- the user ----------

// From a button or a menu
void MainWindow::userCommand(int id)
{
    command(id);
    const HWND focus = GetFocus();                          // a button takes it when it is clicked, and loses it when it is disabled
    wchar_t type[16] = L"";
    if (focus) GetClassNameW(focus, type, 16);
    if (!focus || (GetParent(focus) == m_main.window && lstrcmpiW(type, L"BUTTON") == 0)) focusKeys();
}

bool MainWindow::pressKey(const calc32::KeyPress &press) { return m_events && m_events->key(press); }

bool MainWindow::translate(const MSG &m)
{
    if (m.message != WM_KEYDOWN && m.message != WM_CHAR) return false;
    if (m_stat.window && (m.hwnd == m_stat.window || IsChild(m_stat.window, m.hwnd))) {
        if (m.message != WM_KEYDOWN || m.wParam != VK_ESCAPE) return m.message == WM_KEYDOWN && m.wParam == VK_RETURN;    // Enter is not one of its buttons
        SendMessageW(m_stat.window, WM_CLOSE, 0, 0);
        return true;
    }
    if (m.hwnd != m_main.window && !IsChild(m_main.window, m.hwnd)) return false;

    calc32::KeyPress press;
    press.repeat = m.lParam & 1 << 30;
    const bool alt = GetKeyState(VK_MENU) < 0, ctrl = GetKeyState(VK_CONTROL) < 0 && !alt, shift = GetKeyState(VK_SHIFT) < 0;    // Ctrl and Alt: the right Alt
    wchar_t type[16] = L"";
    GetClassNameW(m.hwnd, type, 16);
    const bool combo = lstrcmpiW(type, L"COMBOBOX") == 0;
    if (combo && SendMessageW(m.hwnd, CB_GETDROPPEDSTATE, 0, 0)) return false;

    if (m.message == WM_KEYDOWN) {
        const int k = int(m.wParam);
        const bool copy = ctrl && (k == 'C' || k == VK_INSERT), paste = (ctrl && k == 'V') || (shift && !ctrl && k == VK_INSERT);
        if (copy || paste) { command(copy ? IDM_EDIT_COPY : IDM_EDIT_PASTE); return true; }
        if (ctrl && k >= 'A' && k <= 'Z') { press.ctrl = true; press.ch = char(k); pressKey(press); return true; }
        // the codes of CORE_KEY_* are those of Windows
        if (k == VK_RETURN || k == VK_ESCAPE || k == VK_BACK || k == VK_DELETE || k == VK_INSERT || (k >= VK_F2 && k <= VK_F12)) {
            press.key = k;
            press.ctrl = ctrl;
            pressKey(press);
            return true;
        }
        if (combo) return false;                            // the arrows
        TranslateMessage(&m);                               // makes a WM_CHAR of it; a button would be pressed by the space bar
        return true;
    }
    const wchar_t c = wchar_t(m.wParam);
    // after a unit was chosen its list has the focus and takes letters; the number is for the calculator
    if (combo && (IsCharAlphaW(c) || c <= L' ')) return false;
    if (combo) focusKeys();
    if (c < L' ') return true;
    if (c < 128) press.ch = char(c);
    else         press.letter = narrow(std::wstring(1, wchar_t(ULONG_PTR(CharUpperW(LPWSTR(ULONG_PTR(c)))))));
    pressKey(press);
    return true;
}

LRESULT CALLBACK MainWindow::controlProc(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR owner)
{
    return reinterpret_cast<MainWindow *>(owner)->controlMessage(w, m, wp, lp);
}

LRESULT MainWindow::controlMessage(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    const int id = GetDlgCtrlID(w);
    const bool lcd = id == IDC_TEXT_OUTPUT;
    wchar_t type[16] = L"";
    GetClassNameW(w, type, 16);
    const bool button = lstrcmpiW(type, L"BUTTON") == 0, combo = lstrcmpiW(type, L"COMBOBOX") == 0;
    switch (m) {
    case WM_MOUSEMOVE:
        if (m_hot != w && (button || combo)) {
            const HWND old = m_hot;
            m_hot = w;
            if (old) InvalidateRect(old, nullptr, FALSE);
            InvalidateRect(w, nullptr, FALSE);
            TRACKMOUSEEVENT track { sizeof track, TME_LEAVE, w, 0 };
            TrackMouseEvent(&track);
        }
        break;
    case WM_MOUSELEAVE:
        if (m_hot == w) { m_hot = nullptr; InvalidateRect(w, nullptr, FALSE); }
        break;
    case WM_LBUTTONDBLCLK:
        if (button) { m = WM_LBUTTONDOWN; break; }          // two fast clicks are two digits
        // the whole number, not just the part before the separator
        if (lcd) { SendMessageW(w, EM_SETSEL, 0, -1); return 0; }
        break;
    case WM_LBUTTONDOWN:
        if (lcd && m_history) m_history->select(-1);        // the display is chosen now
        break;
    case WM_SETFOCUS:
        if (lcd) { const LRESULT result = DefSubclassProc(w, m, wp, lp); HideCaret(w); return result; }
        break;
    case WM_CONTEXTMENU:
        if (lcd) { displayMenu(lp); return 0; }
        break;
    case WM_ERASEBKGND:
        if (button || combo) return 1;
        break;
    case WM_PAINT:
    case WM_PRINTCLIENT:
        if (combo) {
            if (m == WM_PRINTCLIENT) { drawCombo(w, HDC(wp)); return 0; }
            PAINTSTRUCT p;
            RECT r;
            GetClientRect(w, &r);
            HDC dc = BeginPaint(w, &p);
            { Canvas canvas(dc, r); drawCombo(w, canvas.dc()); }
            EndPaint(w, &p);
            return 0;
        }
        break;
    case WM_NCDESTROY:
        RemoveWindowSubclass(w, controlProc, 1);
        break;
    }
    return DefSubclassProc(w, m, wp, lp);
}

LRESULT CALLBACK MainWindow::formProc(HWND window, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NCCREATE) SetWindowLongPtrW(window, GWLP_USERDATA, LONG_PTR(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams));
    auto *self = reinterpret_cast<MainWindow *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!self) return DefWindowProcW(window, m, w, l);
    const bool statistics = window == self->m_stat.window || (window != self->m_main.window && self->m_main.window);
    return self->message(statistics ? self->m_stat : self->m_main, window, m, w, l);
}

LRESULT MainWindow::message(FormWindow &form, HWND window, UINT m, WPARAM w, LPARAM l)
{
    const bool main = &form == &m_main;
    auto fieldColours = [this](HDC dc, COLORREF back) {
        SetTextColor(dc, m_painter.palette("text"));
        SetBkColor(dc, back);
        SetDCBrushColor(dc, back);
        return LRESULT(GetStockObject(DC_BRUSH));
    };
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: { const int saved = SaveDC(HDC(w)); paint(form, HDC(w)); RestoreDC(HDC(w), saved); return 0; }
    case WM_PAINT: {
        PAINTSTRUCT p;
        RECT r;
        GetClientRect(window, &r);
        HDC dc = BeginPaint(window, &p);
        {
            Canvas canvas(dc, r);
            const int saved = SaveDC(canvas.dc());
            paint(form, canvas.dc());
            RestoreDC(canvas.dc(), saved);
        }
        EndPaint(window, &p);
        return 0;
    }
    case WM_CTLCOLORSTATIC:                                 // an EDIT that cannot be written to
    case WM_CTLCOLOREDIT:    return fieldColours(HDC(w), m_painter.fieldBackground());
    case WM_CTLCOLORLISTBOX: return fieldColours(HDC(w), HWND(l) == control(IDC_LIST_STAT) ? m_painter.fieldBackground() : m_painter.comboBackground());

    case WM_DRAWITEM: {
        const auto &item = *reinterpret_cast<const DRAWITEMSTRUCT *>(l);
        if (item.CtlType == ODT_MENU) {
            const auto *entry = reinterpret_cast<const MenuItem *>(item.itemData);
            if (entry->broom) { drawBroom(item); return TRUE; }
            Painter::MenuLook look;
            look.bar = entry->bar;
            look.bullet = entry->bullet;
            look.submenu = entry->submenu;
            look.selected = item.itemState & (ODS_SELECTED | ODS_HOTLIGHT);
            look.disabled = item.itemState & (ODS_GRAYED | ODS_DISABLED);
            look.checked = item.itemState & ODS_CHECKED;
            look.hidePrefix = item.itemState & ODS_NOACCEL;
            m_painter.menuItem(item.hDC, item.rcItem, entry->text, look);
            ExcludeClipRect(item.hDC, item.rcItem.left, item.rcItem.top, item.rcItem.right, item.rcItem.bottom);        // or Windows draws a black arrow
        } else if (item.CtlType == ODT_COMBOBOX) {
            if (item.itemState & ODS_COMBOBOXEDIT || int(item.itemID) < 0) return TRUE;        // drawCombo
            const bool selected = item.itemState & ODS_SELECTED;
            std::wstring text(size_t(SendMessageW(item.hwndItem, CB_GETLBTEXTLEN, item.itemID, 0)) + 1, L'\0');
            text.resize(size_t(SendMessageW(item.hwndItem, CB_GETLBTEXT, item.itemID, LPARAM(&text[0]))));
            m_painter.fill(item.hDC, item.rcItem, selected ? m_painter.palette("highlight") : m_painter.comboBackground());
            RECT r = item.rcItem;
            r.left += m_painter.px(6);
            m_painter.text(item.hDC, r, text, m_painter.palette(selected ? "highlighted-text" : "text"), m_painter.font(), DT_LEFT);
        } else {
            drawControl(form, item);
        }
        return TRUE;
    }
    case WM_MEASUREITEM: {
        auto &item = *reinterpret_cast<MEASUREITEMSTRUCT *>(l);
        if (item.CtlType == ODT_MENU) {
            const auto *entry = reinterpret_cast<const MenuItem *>(item.itemData);
            const SIZE size = entry->broom ? SIZE { m_painter.barHeight() + m_painter.px(4) + broomMargin(), m_painter.barHeight() } : m_painter.menuItemSize(entry->text, entry->bar);
            item.itemWidth = UINT(size.cx);
            item.itemHeight = UINT(size.cy);
        } else {
            item.itemHeight = UINT(m_painter.px(17));
        }
        return TRUE;
    }
    case WM_MENUCHAR: {                                     // Windows does not know the letters of items that we draw
        const HMENU menu = HMENU(l);
        const auto upper = [](wchar_t c) { return wchar_t(ULONG_PTR(CharUpperW(LPWSTR(ULONG_PTR(c))))); };
        for (int i = 0; i < GetMenuItemCount(menu); i++) {
            MENUITEMINFOW info {};
            info.cbSize = sizeof info;
            info.fMask = MIIM_DATA;
            GetMenuItemInfoW(menu, UINT(i), TRUE, &info);
            const auto *entry = reinterpret_cast<const MenuItem *>(info.dwItemData);
            const size_t at = entry ? entry->text.find(L'&') : std::wstring::npos;
            if (at != std::wstring::npos && at + 1 < entry->text.size() && upper(entry->text[at + 1]) == upper(wchar_t(LOWORD(w)))) return MAKELRESULT(i, MNC_EXECUTE);
        }
        break;
    }
    case WM_INITMENUPOPUP:
        if (main && m_events && !HIWORD(l)) m_events->menuOpening();
        return 0;
    case WM_NCPAINT:
    case WM_NCACTIVATE: {
        const LRESULT result = DefWindowProcW(window, m, w, l);
        if (!main || !GetMenu(window)) return result;
        RECT inner, outer;                                  // Windows draws a light line below the menu
        GetClientRect(window, &inner);
        MapWindowPoints(window, nullptr, reinterpret_cast<POINT *>(&inner), 2);
        GetWindowRect(window, &outer);
        HDC dc = GetWindowDC(window);
        m_painter.fill(dc, { inner.left - outer.left, inner.top - outer.top - 1, inner.right - outer.left, inner.top - outer.top }, m_painter.palette("window"));
        const HMENU bar = GetMenu(window);                  // and the menu bar between the items, if it does not take our brush (Wine)
        LONG x = inner.left;
        for (int i = 0; i <= GetMenuItemCount(bar); i++) {
            RECT r { inner.right, inner.top, inner.right, inner.top };
            if (i < GetMenuItemCount(bar) && (!GetMenuItemRect(window, bar, UINT(i), &r) || r.bottom > inner.top)) break;
            if (r.left > x) m_painter.fill(dc, { x - outer.left, inner.top - outer.top - m_painter.barHeight(), r.left - outer.left, inner.top - outer.top }, m_painter.palette("window"));
            x = r.right;
        }
        ReleaseDC(window, dc);
        return result;
    }

    case WM_NCMOUSEMOVE:
    case WM_NCMOUSEHOVER:
    case WM_NCMOUSELEAVE:
    case WM_NCLBUTTONDOWN:
        if (main) broomTip(m);
        break;

    case WM_COMMAND: {
        const int id = LOWORD(w), code = HIWORD(w);
        const Control *c = find(form, id);
        if (!l) PostMessageW(m_main.window, WM_COMMAND_LATER, WPARAM(id), 0);           // a menu
        else if (!c || c->kind == Kind::Display) return 0;
        else if (c->kind == Kind::Combo) {
            if (code == CBN_SELCHANGE) PostMessageW(m_main.window, WM_CHOOSE_LATER, WPARAM(id), SendMessageW(HWND(l), CB_GETCURSEL, 0, 0));
        } else if (c->kind == Kind::List) {
            if (code == LBN_DBLCLK) PostMessageW(m_main.window, WM_COMMAND_LATER, IDC_BUTTON_LOAD, 0);
        } else if (code == BN_CLICKED) PostMessageW(m_main.window, WM_COMMAND_LATER, WPARAM(id), 0);
        return 0;
    }
    case WM_COMMAND_LATER: userCommand(int(w)); return 0;
    case WM_CHOOSE_LATER:
        if (m_events && find(m_main, int(w))) m_events->choose(int(w), int(l));
        return 0;
    case WM_TIMER: {
        KillTimer(window, w);
        const auto found = m_flashing.find(w);
        if (found == m_flashing.end()) return 0;
        SendMessageW(found->second, BM_SETSTATE, FALSE, 0);
        m_flashing.erase(found);
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (main && m_history) SendMessageW(m_history->window(), m, w, l);
        return 0;
    case WM_GETMINMAXINFO: {                                // Windows does not make a window larger than the screen by itself
        auto &info = *reinterpret_cast<MINMAXINFO *>(l);
        info.ptMaxTrackSize = { 32000, 32000 };
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(window);                                   // a click beside the controls gives the keys back to the calculator
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        ClientToScreen(window, &p);
        const RECT display = displayPlace();
        if (main && m_history && PtInRect(&display, p)) m_history->select(-1);
        return 0;
    }
    case WM_CONTEXTMENU:
        if (main && displayMenu(l)) return 0;
        break;
    case WM_DPICHANGED: {
        if (!main) return 0;
        const RECT &r = *reinterpret_cast<const RECT *>(l);     // first there, then larger: or it could be on the old monitor again
        SetWindowPos(window, nullptr, r.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        rescale(HIWORD(w));
        return 0;
    }
    case WM_CLOSE:
        if (main) {
            save();
            PostQuitMessage(0);
            ShowWindow(window, SW_HIDE);
        } else {
            closeStatistics();
            SetActiveWindow(m_main.window);
            if (m_events) m_events->closed(calc32::Form::Statistics);
        }
        return 0;
    case WM_ENDSESSION:                                     // Windows shuts down; there will be no WM_CLOSE
        if (main && w) save();
        return 0;
    }
    return DefWindowProcW(window, m, w, l);
}

void MainWindow::save()
{
    RECT r;
    GetWindowRect(m_main.window, &r);
    if (IsIconic(m_main.window)) {                          // it is nowhere now; this is where it was, without the task bar
        WINDOWPLACEMENT place {};
        place.length = sizeof place;
        GetWindowPlacement(m_main.window, &place);
        MONITORINFO monitor { sizeof monitor, {}, {}, 0 };
        GetMonitorInfoW(MonitorFromRect(&place.rcNormalPosition, MONITOR_DEFAULTTONEAREST), &monitor);
        r = place.rcNormalPosition;
        OffsetRect(&r, monitor.rcWork.left - monitor.rcMonitor.left, monitor.rcWork.top - monitor.rcMonitor.top);
    }
    IniSettings().setValue("pos", std::to_string(r.left) + " " + std::to_string(r.top));
    if (m_events) m_events->closed(calc32::Form::Main);
}

void MainWindow::show()
{
    int x = 0, y = 0;
    RECT r;
    GetWindowRect(m_main.window, &r);
    if (std::sscanf(IniSettings().value("pos").c_str(), "%d %d", &x, &y) == 2) {
        const RECT title = { x, y, x + (r.right - r.left), y + 30 };
        if (MonitorFromRect(&title, MONITOR_DEFAULTTONULL)) SetWindowPos(m_main.window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }
    ShowWindow(m_main.window, SW_SHOWNORMAL);
    SetForegroundWindow(m_main.window);
}
