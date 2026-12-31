// The window of Windows: does what a user does, with the messages that Windows sends, and looks at the controls
#include "catch_amalgamated.hpp"
#include "app.h"
#include "layout.h"
#include "mainwindow.h"
#include "system.h"
#include "calc_core.h"
#include <commctrl.h>
#include <cstdlib>
#include <cwchar>
#include <functional>
#include <random>
#include <set>

using namespace calc32;

namespace {
// Passes everything on and remembers the state that was to be shown
struct Recorder : Window {
    MainWindow &w;
    State state;
    Page main, statistics;
    std::string about, question;
    bool answer = false;
    explicit Recorder(MainWindow &window) : w(window) {}
    void setEvents(Events *events) override { w.setEvents(events); }
    std::vector<calc32::Theme> themes() const override { return w.themes(); }
    void setTheme(const std::string &key) override { w.setTheme(key); }
    void buildForm(Form form, const Page &page) override { (form == Form::Main ? main : statistics) = page; w.buildForm(form, page); }
    void closeStatistics() override { w.closeStatistics(); }
    void activateForm(Form form) override { w.activateForm(form); }
    void focusKeys() override { w.focusKeys(); }
    void buildMenu(const std::vector<Menu> &menu) override { w.buildMenu(menu); }
    void showState(const State &s) override { state = s; w.showState(s); }
    void flashButton(int id) override { w.flashButton(id); }
    void showAbout(const std::string &name, const std::string &version, const std::string &text) override { about = name + " " + version + "\n" + text; }
    bool ask(const std::string &, const std::string &text, const std::string &, const std::string &) override { question = text; return answer; }
    bool setScale(int percent) override { return w.setScale(percent); }
    std::string selectedText() const override { return w.selectedText(); }
    int selectedRow() const override { return w.selectedRow(); }
};

// Settings of their own, in the folder for temporary files
std::wstring testFolder()
{
    wchar_t folder[MAX_PATH] = L"";
    GetTempPathW(MAX_PATH, folder);
    return std::wstring(folder) + L"calc32-test-\u0442\u0435\u0441\u0442";      // the name of a user can be Russian, too
}
void removeSettings() { DeleteFileW(IniSettings::file().c_str()); RemoveDirectoryW(IniSettings::folder.c_str()); }

struct Calculator {
    MainWindow window;
    Recorder recorder;
    WinClipboard clipboard;
    IniSettings settings;
    App app;

    static MainWindow &fresh(MainWindow &w) { IniSettings::folder = testFolder(); removeSettings(); return w; }
    explicit Calculator(int layout = LAYOUT_SCIENTIFIC, std::map<std::string, std::string> saved = {}, int percent = 100)
        : window(percent), recorder(fresh(window)), app(recorder, clipboard, settings, { ",", "\xC2\xA0", "ru", "Windows API" })
    {
        settings.setValue("layout", std::to_string(layout));
        for (const auto &s : saved) settings.setValue(s.first, s.second);
        app.start();
        window.show();
        pump();
    }
    ~Calculator() { removeSettings(); }

    // The message loop of main.cpp
    void pump()
    {
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); ) {
            if (m.message == WM_QUIT) { quit = true; continue; }
            if (window.translate(m)) continue;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    bool quit = false;

    HWND control(int id) { HWND w = window.control(id); INFO("control " << id); REQUIRE(w); return w; }
    void mouse(HWND w, UINT message, int x = 5, int y = 5) { SendMessageW(w, message, MK_LBUTTON, MAKELPARAM(x, y)); }
    void click(int id)
    {
        HWND w = control(id);
        if (!IsWindowEnabled(w) || !(GetWindowLongW(w, GWL_STYLE) & WS_VISIBLE)) return;        // as with a mouse
        mouse(w, WM_LBUTTONDOWN);
        mouse(w, WM_LBUTTONUP);
        pump();
    }
    void key(int code, bool repeat = false) { PostMessageW(GetFocus() ? GetFocus() : window.window(), WM_KEYDOWN, WPARAM(code), repeat ? 1 << 30 | 1 : 1); pump(); }
    void type(const std::string &utf8) { for (wchar_t c : wide(utf8)) { PostMessageW(GetFocus() ? GetFocus() : window.window(), WM_CHAR, c, 1); pump(); } }
    void ctrl(char letter)
    {
        BYTE keys[256];
        GetKeyboardState(keys);
        keys[VK_CONTROL] = 0x80;
        SetKeyboardState(keys);
        key(letter);
        keys[VK_CONTROL] = 0;
        SetKeyboardState(keys);
    }
    void choose(int id) { SendMessageW(window.window(), WM_COMMAND, WPARAM(id), 0); pump(); }    // from the menu
    static std::string text(HWND w)
    {
        std::wstring s(size_t(GetWindowTextLengthW(w)) + 1, L'\0');
        s.resize(size_t(GetWindowTextW(w, &s[0], int(s.size()))));
        return narrow(s);
    }
    std::string lcd() { return text(control(IDC_TEXT_OUTPUT)); }
};

RECT placeIn(HWND parent, HWND w)
{
    RECT r;
    GetWindowRect(w, &r);
    MapWindowPoints(nullptr, parent, reinterpret_cast<POINT *>(&r), 2);
    return r;
}

// A control or a form, drawn into memory: also what is not on the screen
struct Picture {
    int width, height;
    std::vector<unsigned> pixels;                   // 0xRRGGBB
    Picture(int w, int h, const std::function<void(HDC, RECT)> &draw) : width(w), height(h)
    {
        BITMAPINFO info {};
        info.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
        void *bits = nullptr;
        HDC dc = CreateCompatibleDC(nullptr);
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        const HGDIOBJ old = SelectObject(dc, bitmap);
        draw(dc, { 0, 0, w, h });
        INFO(w << " x " << h);
        REQUIRE(bits);
        GdiFlush();
        pixels.assign(static_cast<unsigned *>(bits), static_cast<unsigned *>(bits) + w * h);
        for (unsigned &p : pixels) p &= 0xFFFFFF;
        SelectObject(dc, old);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }
    unsigned at(int x, int y) const { return pixels[size_t(y * width + x)]; }
    std::set<unsigned> colours() const { return { pixels.begin(), pixels.end() }; }
};

Picture button(HWND form, HWND w, UINT state = 0)
{
    RECT r;
    GetClientRect(w, &r);
    return Picture(r.right, r.bottom, [&](HDC dc, RECT all) {
        const DRAWITEMSTRUCT item { ODT_BUTTON, UINT(GetDlgCtrlID(w)), 0, ODA_DRAWENTIRE, state | (IsWindowEnabled(w) ? 0 : ODS_DISABLED), w, dc, all, 0 };
        SendMessageW(form, WM_DRAWITEM, item.CtlID, LPARAM(&item));
    });
}

Picture form(HWND w)
{
    RECT r;
    GetClientRect(w, &r);
    return Picture(r.right, r.bottom, [&](HDC dc, RECT) { SendMessageW(w, WM_PRINTCLIENT, WPARAM(dc), PRF_CLIENT); });
}

// Does the window show what the calculator says?
std::string wrong(Calculator &c)
{
    for (const bool main : { true, false }) {
        const HWND form = main ? c.window.window() : c.window.statistics();
        if (!form) continue;
        for (const Control &k : (main ? c.recorder.main : c.recorder.statistics).controls) {
            const auto s = c.recorder.state.find(k.id);
            HWND w = c.window.control(k.id);
            if (k.id == IDC_STATIC || s == c.recorder.state.end() || !w) continue;
            const std::string name = "control " + std::to_string(k.id) + ": ";
            const LONG style = GetWindowLongW(w, GWL_STYLE);
            if (bool(style & WS_VISIBLE) != s->second.visible) return name + "visible";
            if (!(style & WS_DISABLED) != s->second.enabled) return name + "enabled";
            if (GetParent(w) != form) return name + "in another window";
            if (k.kind == Kind::Combo) {
                if (SendMessageW(w, CB_GETCURSEL, 0, 0) != s->second.current) return name + "chosen line";
                if (SendMessageW(w, CB_GETCOUNT, 0, 0) != LRESULT(s->second.list.size())) return name + "lines";
            } else if (k.kind == Kind::List) {
                if (SendMessageW(w, LB_GETCOUNT, 0, 0) != LRESULT(s->second.list.size())) return name + "lines";
            } else if (k.kind != Kind::History && Calculator::text(w) != s->second.text) return name + Calculator::text(w) + ", not " + s->second.text;
        }
    }
    const HMENU bar = GetMenu(c.window.window());
    for (const auto &s : c.recorder.state) {
        const UINT state = GetMenuState(bar, UINT(s.first), MF_BYCOMMAND);
        if (state == UINT(-1)) continue;
        if (bool(state & MF_CHECKED) != s.second.checked || !(state & MF_GRAYED) != s.second.enabled) return "menu item " + std::to_string(s.first);
    }
    return {};
}

int textWidth(HWND w, const std::wstring &s, HFONT font)
{
    HDC dc = GetDC(w);
    const HGDIOBJ old = SelectObject(dc, font);
    SIZE size;
    GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size);
    SelectObject(dc, old);
    ReleaseDC(w, dc);
    return size.cx;
}
}

TEST_CASE("clicks and keys")
{
    Calculator c;
    for (int id : { IDC_BUTTON_1, IDC_BUTTON_2, IDC_BUTTON_MULT, IDC_BUTTON_LEFTPAR, IDC_BUTTON_3, IDC_BUTTON_ADD, IDC_BUTTON_4, IDC_BUTTON_RIGHTPAR, IDC_BUTTON_EQU }) c.click(id);
    CHECK(c.lcd() == "84,");
    c.key(VK_ESCAPE);
    CHECK(c.lcd() == "0,");
    c.type("12,5*4");
    c.key(VK_RETURN);
    CHECK(c.lcd() == "50,");
    c.type("987");
    c.key(VK_BACK);
    CHECK(c.lcd() == "98,");
    c.key(VK_DELETE);
    CHECK(c.lcd() == "0,");
    c.type("7");
    c.key(VK_F9);
    CHECK(c.lcd() == "-7,");
    c.key(VK_F5);
    CHECK(c.lcd() == "FFFFFFFFFFFFFFF9");
    c.key(VK_ESCAPE);
    c.type("ФИсву");                                                        // a Russian keyboard
    CHECK(c.lcd() == "ABCDE");
    c.type(" \t\x01");
    CHECK(c.lcd() == "ABCDE");
    CHECK(wrong(c) == "");
}

TEST_CASE("two fast clicks are two digits, and a held key repeats only digits")
{
    Calculator c;
    HWND five = c.control(IDC_BUTTON_5);
    for (UINT m : { WM_LBUTTONDOWN, WM_LBUTTONUP, WM_LBUTTONDBLCLK, WM_LBUTTONUP, WM_LBUTTONDOWN, WM_LBUTTONUP }) c.mouse(five, m);
    c.pump();
    CHECK(c.lcd() == "555,");
    c.mouse(five, WM_LBUTTONDOWN);
    c.mouse(five, WM_MOUSEMOVE, -50, -50);                                  // let go beside it
    c.mouse(five, WM_LBUTTONUP, -50, -50);
    c.pump();
    CHECK(c.lcd() == "555,");
    c.key(VK_ESCAPE);
    c.type("5+3");
    for (bool repeat : { false, true, true }) c.key(VK_RETURN, repeat);
    CHECK(c.lcd() == "8,");
}

// A button keeps nothing: after a click the space bar and Enter go to the calculator
TEST_CASE("the keys belong to the calculator")
{
    Calculator c(LAYOUT_CONVERSION);
    c.click(IDC_BUTTON_7);
    c.key(VK_SPACE);
    c.type("+1");
    c.key(VK_RETURN);
    CHECK(c.lcd() == "8,");
    SetFocus(c.control(IDC_BUTTON_7));
    c.key(VK_SPACE);
    CHECK(c.lcd() == "8,");
    HWND from = c.control(IDC_COMBO_FROM);                                  // after a unit was chosen
    SetFocus(from);
    c.type("4");
    CHECK(c.lcd() == "4,");
    CHECK(GetFocus() == c.window.window());
}

TEST_CASE("unit conversion")
{
    Calculator c(LAYOUT_CONVERSION);
    auto choose = [&c](int id, const std::string &name) {
        HWND box = c.control(id);
        const LRESULT row = SendMessageW(box, CB_FINDSTRINGEXACT, WPARAM(-1), LPARAM(wide(name).c_str()));
        INFO(name);
        REQUIRE(row >= 0);
        SendMessageW(box, CB_SETCURSEL, WPARAM(row), 0);
        SendMessageW(c.window.window(), WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), LPARAM(box));
        c.pump();
        CHECK(SendMessageW(box, CB_GETCURSEL, 0, 0) == row);
    };
    choose(IDC_COMBO_CATEGORY, "Мощность");
    choose(IDC_COMBO_FROM, "лошадиная сила (метрическая)");
    choose(IDC_COMBO_TO, "ватт");
    c.type("2");
    c.click(IDC_BUTTON_CONVERT);
    CHECK(c.lcd() == "1470,9975");
    CHECK(wrong(c) == "");
}

TEST_CASE("the menu")
{
    Calculator c;
    const HMENU bar = GetMenu(c.window.window());
    REQUIRE(GetMenuItemCount(bar) == 5);
    // Alt and a letter, also in a menu that is open
    auto letter = [&](HMENU menu, wchar_t l) { return SendMessageW(c.window.window(), WM_MENUCHAR, MAKEWPARAM(l, MF_POPUP), LPARAM(menu)); };
    CHECK(letter(bar, L'п') == MAKELRESULT(0, MNC_EXECUTE));
    CHECK(letter(bar, L'И') == MAKELRESULT(1, MNC_EXECUTE));
    CHECK(HIWORD(letter(bar, L'q')) == MNC_IGNORE);
    CHECK(letter(GetSubMenu(bar, 0), L'К') == MAKELRESULT(0, MNC_EXECUTE));
    c.choose(IDM_VIEW_HEX);
    CHECK(c.recorder.state.at(IDC_RADIO_HEX).checked);
    CHECK(wrong(c) == "");
    c.choose(IDM_VIEW_STANDARD);
    CHECK(GetMenuItemCount(GetMenu(c.window.window())) == 4);
    CHECK_FALSE(c.window.control(IDC_BUTTON_SIN));
    c.choose(IDM_VIEW_CONVERSION);
    CHECK(c.window.control(IDC_COMBO_TO));
    c.choose(IDM_HELP_ABOUT);
    CHECK(c.recorder.about.find("Windows API") != std::string::npos);
    CHECK(wrong(c) == "");
    // Paste is chosen when the menu opens
    const HMENU edit = GetSubMenu(GetMenu(c.window.window()), 0);
    c.clipboard.setText("77");
    SendMessageW(c.window.window(), WM_INITMENUPOPUP, WPARAM(edit), 0);
    CHECK_FALSE(GetMenuState(edit, IDM_EDIT_PASTE, MF_BYCOMMAND) & MF_GRAYED);
    c.choose(IDM_EDIT_PASTE);
    CHECK(c.lcd() == "77,");
}

TEST_CASE("copy and paste")
{
    Calculator c;
    c.type("1234,5");
    c.ctrl('C');
    CHECK(c.clipboard.text() == "1234,5");
    HWND lcd = c.control(IDC_TEXT_OUTPUT);
    SendMessageW(lcd, EM_SETSEL, 1, 3);
    c.ctrl('C');
    CHECK(c.clipboard.text() == "23");
    c.mouse(lcd, WM_LBUTTONDBLCLK);
    CHECK(c.window.selectedText() == "1234,5");
    c.clipboard.setText("2*21=");
    c.ctrl('V');
    CHECK(c.lcd() == "42,");
    CHECK(c.window.selectedText() == "");
    c.clipboard.setText("π und ü");                                         // UTF-16 and back
    CHECK(c.clipboard.text() == "π und ü");
}

TEST_CASE("the history")
{
    Calculator c;
    c.ctrl('H');
    REQUIRE(c.window.history());
    c.type("2+3");
    c.key(VK_RETURN);
    c.type("6*7");
    c.key(VK_RETURN);
    HistoryView &history = *c.window.history();
    RECT second = history.place(1);
    CHECK(second.top > 20);
    c.mouse(history.window(), WM_LBUTTONDOWN, 10, second.top + 3);
    CHECK(history.row() == 1);
    CHECK(narrow(history.selectedResult()) == "5");
    c.ctrl('C');
    CHECK(c.clipboard.text() == "5");
    c.mouse(history.window(), WM_LBUTTONDBLCLK, 10, second.top + 3);
    c.pump();
    CHECK(c.lcd() == "5,");
    CHECK(history.row() == -1);                                             // the number is chosen now
    c.mouse(history.window(), WM_LBUTTONDOWN, 10, second.top + 3);
    c.mouse(c.control(IDC_TEXT_OUTPUT), WM_LBUTTONDOWN);
    c.mouse(c.control(IDC_TEXT_OUTPUT), WM_LBUTTONUP);
    CHECK(history.row() == -1);

    // many: a scroll bar, the newest is in sight, the wheel moves it
    for (int i = 0; i < 20; i++) c.key(VK_RETURN, false), c.type("+1");
    CHECK(GetWindowLongW(history.window(), GWL_STYLE) & WS_VSCROLL);
    CHECK(history.place(0).top == 0);
    SendMessageW(c.window.window(), WM_MOUSEWHEEL, MAKEWPARAM(0, WORD(-2 * WHEEL_DELTA)), 0);
    CHECK(history.place(0).top < 0);
    SendMessageW(history.window(), WM_VSCROLL, SB_BOTTOM, 0);
    RECT r, last = history.place(int(c.recorder.state.at(IDC_LIST_HISTORY).list.size()) - 1);
    GetClientRect(history.window(), &r);
    CHECK(last.bottom == r.bottom);
    SendMessageW(history.window(), WM_VSCROLL, SB_TOP, 0);
    CHECK(history.place(0).top == 0);

    // the broom is the last item of the menu bar and ends where the history ends
    const HWND window = c.window.window();
    const HMENU bar = GetMenu(window);
    const int broom = GetMenuItemCount(bar) - 1;
    REQUIRE(GetMenuItemID(bar, broom) == UINT(IDC_BUTTON_CLEAR_HISTORY));
    RECT place, frame, help;
    REQUIRE(GetMenuItemRect(window, bar, UINT(broom), &place));
    REQUIRE(GetMenuItemRect(window, bar, UINT(broom - 1), &help));
    GetWindowRect(history.window(), &frame);
    CHECK(place.top == help.top);                                           // one line
    CHECK(place.left > frame.left);
    CHECK(place.right >= frame.right);
    MENUITEMINFOW info {};
    info.cbSize = sizeof info;
    info.fMask = MIIM_DATA;
    GetMenuItemInfoW(bar, UINT(broom), TRUE, &info);
    auto drawn = [&](UINT state) {
        return Picture(place.right - place.left, place.bottom - place.top, [&](HDC dc, RECT all) {
            const DRAWITEMSTRUCT item { ODT_MENU, 0, UINT(IDC_BUTTON_CLEAR_HISTORY), ODA_DRAWENTIRE, state, HWND(bar), dc, all, info.dwItemData };
            SendMessageW(window, WM_DRAWITEM, 0, LPARAM(&item));
        });
    };
    const StyleSheet &style = c.window.painter().theme().style;
    CHECK(drawn(0).colours().count(style.palette("text")));
    CHECK_FALSE(drawn(ODS_GRAYED).colours().count(style.palette("text")));
    CHECK(drawn(ODS_HOTLIGHT).pixels != drawn(0).pixels);
    CHECK_FALSE(GetMenuState(bar, UINT(broom), MF_BYPOSITION) & MF_GRAYED);
    c.choose(IDC_BUTTON_CLEAR_HISTORY);
    CHECK(c.recorder.state.at(IDC_LIST_HISTORY).list.empty());
    CHECK_FALSE(GetWindowLongW(history.window(), GWL_STYLE) & WS_VSCROLL);
    CHECK(GetMenuState(bar, UINT(broom), MF_BYPOSITION) & MF_GRAYED);
    c.ctrl('H');
    CHECK_FALSE(c.window.history());
    CHECK(GetMenuItemCount(GetMenu(window)) == broom);
}

TEST_CASE("statistics")
{
    Calculator c;
    c.click(IDC_BUTTON_STA);
    REQUIRE(c.window.statistics());
    CHECK(Calculator::text(c.window.statistics()) == "Статистика");
    CHECK(GetWindow(c.window.statistics(), GW_OWNER) == c.window.window());
    SetActiveWindow(c.window.window());
    SetFocus(c.window.window());
    for (const char *n : { "10", "20", "60" }) { c.type(n); c.click(IDC_BUTTON_DAT); }
    c.click(IDC_BUTTON_AVE);
    CHECK(c.lcd() == "30,");
    HWND list = c.control(IDC_LIST_STAT);
    CHECK(SendMessageW(list, LB_GETCOUNT, 0, 0) == 3);
    SendMessageW(list, LB_SETCURSEL, 1, 0);
    c.click(IDC_BUTTON_LOAD);
    CHECK(c.lcd() == "20,");
    c.click(IDC_BUTTON_CD);
    CHECK(SendMessageW(list, LB_GETCOUNT, 0, 0) == 2);
    CHECK(wrong(c) == "");
    // Enter is not one of its buttons, Escape closes it
    PostMessageW(list, WM_KEYDOWN, VK_RETURN, 1);
    c.pump();
    CHECK(c.window.statistics());
    PostMessageW(list, WM_KEYDOWN, VK_ESCAPE, 1);
    c.pump();
    CHECK_FALSE(c.window.statistics());
    CHECK(wrong(c) == "");
    c.click(IDC_BUTTON_STA);
    CHECK(c.window.statistics());
    c.choose(IDM_VIEW_STANDARD);
    CHECK_FALSE(c.window.statistics());
}

TEST_CASE("the bits of the number")
{
    Calculator c;
    c.type("5");
    c.ctrl('B');
    CHECK(Calculator::text(c.control(IDC_BIT_FIRST)) == "1");
    CHECK(Calculator::text(c.control(IDC_BIT_FIRST + 1)) == "0");
    c.click(IDC_BIT_FIRST + 1);
    CHECK(c.lcd() == "7,");
    c.click(IDC_BIT_FIRST + 63);
    CHECK(c.lcd() == "9223372036854775815,");
    CHECK(wrong(c) == "");
}

// The places are those of the page, nothing is outside of the window, every text fits into its place
TEST_CASE("places and texts in every mode, language, theme and size")
{
    for (int percent : { 100, 150, 200 }) for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (const Language &l : languages()) {
        INFO("scale " << percent << ", mode " << layout << ", " << l.code());
        Calculator c(layout, { { "language", l.code() }, { "history", "true" }, { "bits", "true" }, { "expression", "true" } }, percent);
        const double scale = c.window.painter().px(1000) / 1000.0;
        RECT inside;
        GetClientRect(c.window.window(), &inside);
        CHECK(inside.right == c.window.painter().px(c.recorder.main.width));
        CHECK(inside.bottom == c.window.painter().px(c.recorder.main.height));
        RECT item;                                                          // the bar does not grow with our scale
        REQUIRE(GetMenuItemRect(c.window.window(), GetMenu(c.window.window()), 0, &item));
        TEXTMETRICW letters;
        HDC dc = CreateCompatibleDC(nullptr);
        const HGDIOBJ old = SelectObject(dc, const_cast<Painter &>(c.window.painter()).barFont());
        GetTextMetricsW(dc, &letters);
        SelectObject(dc, old);
        DeleteDC(dc);
        CHECK(letters.tmHeight <= item.bottom - item.top);
        for (int theme = 0; theme < int(::themes().size()); theme++) {
            c.choose(IDM_THEME_FIRST + theme);
            INFO("theme " << ::themes()[size_t(theme)].key);
            for (const bool hex : { false, true }) {
                const bool scientific = layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN;
                if (hex && !scientific) continue;
                if (scientific) c.click(hex ? IDC_RADIO_HEX : IDC_RADIO_DEC);
                for (const Control &k : c.recorder.main.controls) {
                    HWND w = c.window.control(k.id);
                    if (k.id == IDC_STATIC || !w || !(GetWindowLongW(w, GWL_STYLE) & WS_VISIBLE)) continue;
                    INFO("control " << k.id << " " << Calculator::text(w));
                    const RECT r = placeIn(c.window.window(), w);
                    CHECK((r.left >= 0 && r.top >= 0 && r.right <= inside.right && r.bottom <= inside.bottom));
                    if (k.kind != Kind::Button && k.kind != Kind::Bit && k.kind != Kind::Radio && k.kind != Kind::Check) continue;
                    CHECK(std::abs(r.left - k.rect.x * scale) <= 1);
                    CHECK(std::abs(r.top - k.rect.y * scale) <= 1);
                    const bool bold = ::themes()[size_t(theme)].style.look({ "QPushButton", roleName(k.role) }).bold && k.kind == Kind::Button;
                    const int room = r.right - r.left - (k.kind == Kind::Button ? 4 : k.kind == Kind::Bit ? 0 : c.window.painter().px(19));
                    CHECK(textWidth(w, wide(Calculator::text(w)), const_cast<Painter &>(c.window.painter()).font(11, bold)) <= room);
                }
            }
        }
        CHECK(wrong(c) == "");
    }
}

TEST_CASE("long numbers fit")
{
    for (const char *theme : { "light", "modern-light" }) for (int layout = 0; layout <= LAYOUT_RPN; layout++) {
        Calculator c(layout, { { "theme", theme } });
        HWND lcd = c.control(IDC_TEXT_OUTPUT);
        auto font = [&] { return HFONT(SendMessageW(lcd, WM_GETFONT, 0, 0)); };
        const HFONT large = font();
        if (layout == LAYOUT_RPN) for (const char *part : { "1", "3/", "10000000/" }) { c.type(part); if (*part == '1' && !part[1]) c.key(VK_RETURN); }
        else c.type("1/3=/10000000=");
        CHECK(c.lcd().size() >= 36);
        RECT r;
        GetClientRect(lcd, &r);
        CHECK(textWidth(lcd, wide(c.lcd()), font()) <= r.right);
        c.key(VK_ESCAPE);
        CHECK(font() == large);
        LOGFONTW f;
        GetObjectW(large, sizeof f, &f);
        CHECK((f.lfWeight > 500) == (std::string(theme) == "modern-light"));
    }
}

// Reverse Polish notation: the three lines above the number are drawn by the window
TEST_CASE("the stack")
{
    for (const char *theme : { "light", "dark" }) for (int percent : { 100, 150 }) {
        INFO(theme << " " << percent);
        Calculator c(LAYOUT_RPN, { { "theme", theme } }, percent);
        const HWND window = c.window.window();
        const Painter &painter = c.window.painter();
        const RECT lcd = placeIn(window, c.control(IDC_TEXT_OUTPUT));
        const Control *field = nullptr;
        for (const Control &k : c.recorder.main.controls) if (k.kind == Kind::Display) field = &k;
        REQUIRE((field && field->stack));
        const int top = painter.px(field->rect.y + 3), line = painter.px(19), left = painter.px(field->rect.x + 5), right = painter.px(field->rect.x + field->rect.w - 5);
        CHECK(lcd.top >= top + 3 * line);                       // they do not cover each other
        CHECK(lcd.bottom < painter.px(field->rect.y + field->rect.h));
        auto ink = [&](const Picture &page, int from, int to, int i) {      // how many points of a line are not of the background
            int points = 0;
            for (int y = top + i * line; y < top + (i + 1) * line; y++) for (int x = from; x < to; x++) points += page.at(x, y) != page.at(left - 2, top);
            return points;
        };
        const Picture before = form(window);
        c.type("888");
        for (int i = 0; i < 3; i++) c.key(VK_RETURN);
        const Picture after = form(window);
        for (int i = 0; i < 3; i++) {
            CHECK(ink(after, left, left + painter.px(14), i) > 5);
            CHECK(ink(after, right - painter.px(40), right, i) > 2 * ink(before, right - painter.px(40), right, i));
            CHECK(ink(after, right - painter.px(100), right - painter.px(40), i) == 0);
        }
        c.click(IDC_RADIO_BIN);                                 // 64 digits, and the names are still there
        c.key(VK_ESCAPE);
        c.click(IDC_BUTTON_NOT);
        c.key(VK_RETURN);
        CHECK(ink(form(window), left + painter.px(14), left + painter.px(17), 2) == 0);
        CHECK(ink(form(window), left + painter.px(18), right, 2) > 100);
    }
}

// By the pixels: what the files of shared/themes say
TEST_CASE("the themes")
{
    Calculator c(LAYOUT_SCIENTIFIC, { { "history", "true" }, { "expression", "true" } });
    const HWND window = c.window.window();
    for (int t = 0; t < int(::themes().size()); t++) {
        const StyleSheet &style = ::themes()[size_t(t)].style;
        INFO("theme " << ::themes()[size_t(t)].key);
        c.choose(IDM_THEME_FIRST + t);
        CHECK(c.settings.value("theme") == ::themes()[size_t(t)].key);
        const Picture page = form(window);
        CHECK(page.at(1, page.height - 2) == style.palette("window"));
        const RECT lcd = placeIn(window, c.control(IDC_TEXT_OUTPUT));
        CHECK(page.at(lcd.left + 20, lcd.top + 2) == (style.look({ "QFrame", "field" }).background.kind == Fill::Plain ? style.look({ "QFrame", "field" }).background.stops[0].second : style.palette("base")));
        for (int id : { IDC_BUTTON_7, IDC_BUTTON_ADD, IDC_BUTTON_EQU, IDC_BUTTON_SIN, IDC_BUTTON_MR, IDC_BUTTON_CE, IDC_BUTTON_PI, IDC_BUTTON_STA, IDC_BUTTON_A }) {
            HWND w = c.control(id);
            const Control *k = nullptr;
            for (const Control &all : c.recorder.main.controls) if (all.id == id) k = &all;
            for (const bool pressed : { false, true }) {
                if (pressed && !IsWindowEnabled(w)) continue;
                INFO("button " << id << (pressed ? ", pressed" : ""));
                Part part { "QPushButton", roleName(k->role) };
                part.disabled = !IsWindowEnabled(w);
                part.pressed = pressed;
                const Look look = style.look(part);
                const Picture picture = button(window, w, pressed ? ODS_SELECTED : 0);
                const unsigned back = picture.at(5, picture.height - 6);
                if (look.background.kind == Fill::Plain) CHECK(back == look.background.stops[0].second);
                if (look.background.kind == Fill::None)  CHECK(back == style.palette("window"));
                CHECK(picture.colours().count(look.color));                 // the letters
                if (look.border > 0) CHECK(picture.at(0, picture.height / 2) == look.borderColor);
            }
        }
        CHECK(button(window, c.control(IDC_RADIO_DEC)).pixels != button(window, c.control(IDC_RADIO_HEX)).pixels);
        CHECK(button(window, c.control(IDC_CHECK_INV)).at(60 < button(window, c.control(IDC_CHECK_INV)).width ? 60 : 0, 0) == style.palette("window"));
    }
}

// Lines of several pixels: the upper and the lower one meet at 45 degrees, so the corner is the same seen from both sides
TEST_CASE("the corners of the frames")
{
    for (const char *theme : { "light", "classic", "dark" }) {
        INFO(theme);
        Calculator c(LAYOUT_SCIENTIFIC, { { "theme", theme } }, 300);
        const Picture page = form(c.window.window());
        const Painter &painter = c.window.painter();
        for (const Control &k : c.recorder.main.controls) {
            if (k.kind != Kind::Frame && k.kind != Kind::Indicator) continue;
            const int left = painter.px(k.rect.x), bottom = painter.px(k.rect.y + k.rect.h) - 1, right = painter.px(k.rect.x + k.rect.w) - 1, top = painter.px(k.rect.y);
            const unsigned upper = page.at(left, (top + bottom) / 2), lower = page.at((left + right) / 2, bottom);
            CHECK(upper != lower);
            for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
                if (i == j) continue;
                CHECK(page.at(left + i, bottom - j) == (i < j ? upper : lower));
                CHECK(page.at(right - i, top + j) == (i > j ? upper : lower));
            }
        }
    }
}

TEST_CASE("the button under the mouse")
{
    Calculator c;
    HWND w = c.control(IDC_BUTTON_7);
    const auto before = button(c.window.window(), w).pixels;
    SendMessageW(w, WM_MOUSEMOVE, 0, MAKELPARAM(5, 5));
    CHECK(button(c.window.window(), w).pixels != before);
    SendMessageW(w, WM_MOUSELEAVE, 0, 0);
    CHECK(button(c.window.window(), w).pixels == before);
}

TEST_CASE("a pressed key is shown for a moment")
{
    Calculator c;
    c.type("7");
    HWND w = c.control(IDC_BUTTON_7);
    CHECK(SendMessageW(w, BM_GETSTATE, 0, 0) & BST_PUSHED);
    for (int i = 0; i < 100 && SendMessageW(w, BM_GETSTATE, 0, 0) & BST_PUSHED; i++) { Sleep(10); c.pump(); }
    CHECK_FALSE(SendMessageW(w, BM_GETSTATE, 0, 0) & BST_PUSHED);
    c.type("8");
    c.choose(IDM_HISTORY);                                                  // the button is replaced before
    Sleep(150);
    c.pump();
    CHECK(c.lcd() == "78,");
}

TEST_CASE("another monitor")
{
    Calculator c;
    c.type("1234");
    c.click(IDC_BUTTON_STA);
    RECT before, r;
    GetClientRect(c.window.window(), &before);
    SetWindowPos(c.window.window(), nullptr, 100, 100, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    static std::vector<RECT> places;                                        // of the window, one after another
    places.clear();
    SetWindowSubclass(c.window.window(), [](HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) -> LRESULT {
        if (m == WM_WINDOWPOSCHANGED) { RECT now; GetWindowRect(w, &now); places.push_back(now); }
        return DefSubclassProc(w, m, wp, lp);
    }, 77, 0);
    RECT old;
    GetWindowRect(c.window.window(), &old);
    const RECT place = { 10, 10, 900, 900 };
    SendMessageW(c.window.window(), WM_DPICHANGED, MAKEWPARAM(144, 144), LPARAM(&place));
    c.pump();
    REQUIRE_FALSE(places.empty());
    for (const RECT &p : places) if (p.right - p.left != old.right - old.left) CHECK((p.left == 10 && p.top == 10));     // it grows only where it belongs
    GetClientRect(c.window.window(), &r);
    CHECK(r.right == c.window.painter().px(c.recorder.main.width));
    CHECK(r.right > before.right * 14 / 10);
    CHECK(c.lcd() == "1234,");
    CHECK(wrong(c) == "");
    c.click(IDC_BUTTON_5);
    CHECK(c.lcd() == "12345,");
}

TEST_CASE("closing saves the place and the settings")
{
    {
        Calculator c;
        SetWindowPos(c.window.window(), nullptr, 77, 66, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        c.choose(IDM_VIEW_GROUP);
        c.choose(IDM_VIEW_STANDARD);
        SendMessageW(c.window.window(), WM_CLOSE, 0, 0);
        c.pump();
        CHECK(c.quit);
        CHECK(c.settings.value("pos") == "77 66");
        CHECK(c.settings.value("layout") == "1");
        CHECK(c.settings.value("UseSep") == "true");
        CHECK(c.settings.value("nothing") == "");
    }
    {
        Calculator c(LAYOUT_STANDARD, { { "pos", "55 44" } });
        RECT r;
        GetWindowRect(c.window.window(), &r);
        CHECK((r.left == 55 && r.top == 44));
    }
    Calculator c(LAYOUT_STANDARD, { { "pos", "30000 30000" } });            // that monitor is gone
    RECT r;
    GetWindowRect(c.window.window(), &r);
    CHECK(r.left < 20000);
}

// Also a minimized window has a place, and Windows closes no windows when it shuts down
TEST_CASE("closing from the task bar and with Windows")
{
    for (const UINT message : { UINT(WM_CLOSE), UINT(WM_ENDSESSION) }) for (const bool minimized : { false, true }) {
        INFO((message == WM_CLOSE ? "closed" : "the session ends") << (minimized ? ", minimized" : ""));
        Calculator c(LAYOUT_STANDARD, { { "pos", "11 12" } });
        SetWindowPos(c.window.window(), nullptr, 77, 66, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        c.choose(IDM_VIEW_SCIENTIFIC);
        if (minimized) ShowWindow(c.window.window(), SW_MINIMIZE);
        c.pump();
        if (message == WM_ENDSESSION) {
            CHECK(SendMessageW(c.window.window(), WM_QUERYENDSESSION, 0, 0));
            SendMessageW(c.window.window(), message, FALSE, 0);             // it does not end after all
            CHECK(c.settings.value("pos") == "11 12");
        }
        SendMessageW(c.window.window(), message, TRUE, 0);
        CHECK(c.settings.value("pos") == "77 66");
        CHECK(c.settings.value("layout") == "0");
    }
}

// The menu that the right button opens at this place of the screen, or the key of the keyboard: -1
struct OpenedMenu { int items = 0; RECT place {}; };
static OpenedMenu openMenu(HWND w, LPARAM where)
{
    static OpenedMenu found;
    found = {};
    const UINT_PTR timer = SetTimer(nullptr, 0, 50, [](HWND, UINT, UINT_PTR, DWORD) {
        const HWND popup = FindWindowW(L"#32768", nullptr);
        if (!popup || !IsWindowVisible(popup)) return;
        found.items = GetMenuItemCount(HMENU(SendMessageW(popup, 0x01E1, 0, 0)));      // MN_GETHMENU
        GetWindowRect(popup, &found.place);
        EndMenu();
    });
    SendMessageW(w, WM_CONTEXTMENU, WPARAM(w), where);
    KillTimer(nullptr, timer);
    return found;
}

TEST_CASE("the right button")
{
    for (int layout : { LAYOUT_SCIENTIFIC, LAYOUT_RPN }) {
        INFO("mode " << layout);
        Calculator c(layout, { { "expression", "true" }, { "history", "true" } });
        const HWND window = c.window.window(), lcd = c.control(IDC_TEXT_OUTPUT);
        RECT number;
        GetWindowRect(lcd, &number);
        for (const int up : { 0, 1 }) {                                     // on the number, and on what is drawn above it
            INFO((up ? "above the number" : "on the number"));
            const POINT p { number.left + 30, up ? number.top - 12 : number.top + 3 };
            const OpenedMenu menu = openMenu(up ? window : lcd, MAKELPARAM(p.x, p.y));
            CHECK(menu.items == 2);
            CHECK((std::abs(menu.place.left - p.x) < 20 && std::abs(menu.place.top - p.y) < 20));
        }
        c.type(layout == LAYOUT_RPN ? "1+" : "1+1=");                       // a click above the number chooses the display, too
        const HWND history = c.control(IDC_LIST_HISTORY);
        c.mouse(history, WM_LBUTTONDOWN, 20, 20);
        CHECK(c.window.selectedText() != "");
        RECT client;
        GetWindowRect(lcd, &client);
        MapWindowPoints(nullptr, window, reinterpret_cast<POINT *>(&client), 2);
        c.mouse(window, WM_LBUTTONDOWN, client.left + 30, client.top - 12);
        CHECK(c.window.selectedText() == "");

        const OpenedMenu menu = openMenu(lcd, -1);                          // the key: at the number, not in the corner of the screen
        CHECK(menu.items == 2);
        CHECK((menu.place.left >= number.left && menu.place.top >= number.top));
        RECT r;
        GetWindowRect(c.control(IDC_BUTTON_7), &r);
        CHECK(openMenu(c.control(IDC_BUTTON_7), MAKELPARAM(r.left + 5, r.top + 5)).items == 0);
        CHECK(openMenu(window, MAKELPARAM(r.left - 1, r.top + 5)).items == 0);
    }
}

// At once and without a question; the calculation and all windows stay
TEST_CASE("another scale")
{
    Calculator c(LAYOUT_SCIENTIFIC, { { "history", "true" }, { "bits", "true" } });
    c.type("2+3=");
    c.click(IDC_BUTTON_MS);
    c.type("1234");
    c.click(IDC_BUTTON_STA);
    const HWND window = c.window.window(), seven = c.control(IDC_BUTTON_7);
    const int one = c.window.painter().px(1000);
    for (int i : { 2, scaleCount - 1, 1, 0 }) {
        INFO("scale " << scales[i]);
        c.choose(IDM_SCALE_FIRST + i);
        CHECK(c.window.painter().px(1000) == one * scales[i] / 100);
        RECT r;
        GetClientRect(window, &r);
        CHECK((r.right == c.window.painter().px(c.recorder.main.width) && r.bottom == c.window.painter().px(c.recorder.main.height)));
        GetClientRect(c.window.statistics(), &r);
        CHECK((r.right == c.window.painter().px(c.recorder.statistics.width) && r.bottom == c.window.painter().px(c.recorder.statistics.height)));
        const RECT place = placeIn(window, seven);
        for (const Control &k : c.recorder.main.controls) if (k.id == IDC_BUTTON_7) CHECK(place.left == c.window.painter().px(k.rect.x));
        CHECK(c.settings.value("scale") == std::to_string(scales[i]));
        CHECK(c.recorder.state.at(IDM_SCALE_FIRST + i).checked);
        CHECK(c.lcd() == "1234,");
        CHECK(wrong(c) == "");
    }
    CHECK(c.control(IDC_BUTTON_7) == seven);                                // even the controls are the same
    CHECK(c.recorder.state.at(IDC_LIST_HISTORY).list.size() == 1);
    c.click(IDC_BUTTON_MR);
    CHECK(c.lcd() == "5,");
    CHECK(c.recorder.question.empty());
    CHECK_FALSE(c.quit);
}

// Fonts, brushes and bitmaps: the second time takes no more than the first. (Wine always counts 0)
TEST_CASE("nothing is left behind")
{
    auto objects = [] { return GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS); };
    auto user = [](Calculator &c) {
        for (int i = 0; i < int(::themes().size()); i++) c.choose(IDM_THEME_FIRST + i);
        for (int id : std::initializer_list<int> { IDM_VIEW_STANDARD, IDM_VIEW_CONVERSION, IDM_VIEW_RPN, IDM_VIEW_SCIENTIFIC, IDM_HISTORY, IDM_BITS, IDM_EXPRESSION }) c.choose(id);
        c.type("123+4=");
        c.click(IDC_BUTTON_STA);
        c.window.closeStatistics();
        for (HWND w = GetWindow(c.window.window(), GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        for (int id : { IDM_HISTORY, IDM_BITS, IDM_EXPRESSION }) c.choose(id);
        c.choose(IDM_THEME_FIRST);
    };
    { Calculator c; user(c); }
    const DWORD closed = objects();
    if (!closed) return;                                                    // Wine
    for (int i = 0; i < 3; i++) { Calculator c; user(c); }
    CHECK(objects() <= closed + 1);
    Calculator c;
    user(c);
    const DWORD open = objects();
    for (int i = 0; i < 5; i++) user(c);
    CHECK(objects() <= open + 2);
}

// What Windows and virus scanners read about the file; the tests are linked with the same resources
TEST_CASE("the file says what it is")
{
    auto resource = [](int id, LPCWSTR type) {
        const HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(id), type);
        REQUIRE(found);
        return std::string(static_cast<const char *>(LockResource(LoadResource(nullptr, found))), SizeofResource(nullptr, found));
    };
    const std::string version = resource(1, RT_VERSION), manifest = resource(1, RT_MANIFEST);
    for (const wchar_t *text : { L"ksrp1984", L"OriginalFilename", L"calc32.exe", L"LegalCopyright", L"ProductVersion", L"" CALC_VERSION })
        CHECK(version.find(std::string(reinterpret_cast<const char *>(text), std::wcslen(text) * sizeof(wchar_t))) != std::string::npos);
    CHECK(manifest.find("asInvoker") != std::string::npos);
    CHECK(manifest.find("Common-Controls") != std::string::npos);
}

TEST_CASE("the file of the settings")
{
    IniSettings::folder = testFolder();
    removeSettings();
    IniSettings settings;
    CHECK(settings.value("theme") == "");                                   // neither the file nor its folder is there
    settings.setValue("theme", "modern-dark");
    settings.setValue("pos", "-7 66");
    settings.setValue("theme", "dark");
    CHECK(GetFileAttributesW(IniSettings::file().c_str()) != INVALID_FILE_ATTRIBUTES);
    CHECK(IniSettings().value("theme") == "dark");
    CHECK(settings.value("pos") == "-7 66");
    CHECK(settings.value("layout") == "");
    removeSettings();
    CHECK(GetFileAttributesW(IniSettings::folder.c_str()) == INVALID_FILE_ATTRIBUTES);
    IniSettings::folder.clear();                                            // no %APPDATA%: nothing is saved, nothing breaks
    settings.setValue("theme", "dark");
    CHECK(settings.value("theme") == "");
}

// The dialogs belong to Windows: this one opens and closes with the button OK
TEST_CASE("the dialog About")
{
    Calculator c;
    static std::string title;
    title.clear();
    const UINT_PTR timer = SetTimer(nullptr, 0, 50, [](HWND, UINT, UINT_PTR, DWORD) {
        EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM) -> BOOL {
            wchar_t type[16] = L"";
            GetClassNameW(w, type, 16);
            if (lstrcmpW(type, L"#32770") != 0 || !IsWindowVisible(w)) return TRUE;
            title = Calculator::text(w);
            PostMessageW(w, WM_COMMAND, IDOK, 0);
            return FALSE;
        }, 0);
    });
    c.window.showAbout("Calc32", "1.0", "text");
    KillTimer(nullptr, timer);
    CHECK(title == "Calc32");
}

TEST_CASE("Windows itself")
{
    const System s = windowsSystem();
    CHECK_FALSE(s.decimal.empty());
    CHECK(s.language.size() >= 2);
    CHECK(narrow(wide("Градусы \xF0\x9F\xA7\xAE")) == "Градусы \xF0\x9F\xA7\xAE");
    CHECK(wide("").empty());
}

// Any clicks, keys and menus in any order
TEST_CASE("a random user")
{
    std::mt19937 random(3);
    auto any = [&random](size_t n) { return int(random() % n); };
    for (int session = 0; session < 12; session++) {
        Calculator c(session % 4, { { "theme", ::themes()[size_t(any(::themes().size()))].key } });
        std::string log;
        for (int step = 0; step < 250; step++) {
            switch (any(6)) {
            case 0: case 1: {
                const auto &controls = (any(5) || !c.window.statistics() ? c.recorder.main : c.recorder.statistics).controls;
                const Control &k = controls[size_t(any(controls.size()))];
                if (k.id == IDC_STATIC || !c.window.control(k.id) || k.kind == Kind::Combo || k.kind == Kind::Display || k.kind == Kind::List || k.kind == Kind::History) break;
                log += " " + std::to_string(k.id);
                c.click(k.id);
                break;
            }
            case 2: case 3: {
                const std::string keys = "0123456789+-*/=()abcdefsincost!@#%";
                const char k = keys[size_t(any(keys.size()))];
                log += std::string(" '") + k + "'";
                c.type(std::string(1, k));
                break;
            }
            case 4: {
                const int codes[] = { VK_RETURN, VK_BACK, VK_DELETE, VK_ESCAPE, VK_F2, VK_F5, VK_F6, VK_F8, VK_F9, VK_F12, VK_INSERT };
                const int k = codes[any(11)];
                log += " key" + std::to_string(k);
                c.key(k, !any(3));
                break;
            }
            case 5: {
                std::vector<int> ids;
                std::function<void(HMENU)> collect = [&](HMENU menu) {
                    for (int i = 0; i < GetMenuItemCount(menu); i++) {
                        if (HMENU sub = GetSubMenu(menu, i)) { collect(sub); continue; }
                        const int id = int(GetMenuItemID(menu, i));
                        if (id > 0 && !(GetMenuState(menu, UINT(i), MF_BYPOSITION) & (MF_GRAYED | MF_SEPARATOR))) ids.push_back(id);
                    }
                };
                collect(GetMenu(c.window.window()));
                const int id = ids[size_t(any(ids.size()))];
                log += " menu" + std::to_string(id);
                c.choose(id);
                break;
            }
            }
            const std::string problem = wrong(c);
            if (!problem.empty()) { FAIL_CHECK(problem << " after" << log.substr(log.size() > 400 ? log.size() - 400 : 0)); break; }
        }
        CHECK(c.window.window());
    }
}

// SCREENSHOTS=directory: the windows as they are on the screen
TEST_CASE("pictures")
{
    const char *directory = std::getenv("SCREENSHOTS");
    if (!directory) return;
    for (const ::Theme &theme : ::themes()) for (int layout = 0; layout <= LAYOUT_RPN; layout++) {
        const char *all = layout == LAYOUT_SCIENTIFIC ? "true" : "false";
        const char *percent = std::getenv("SCALE");
        Calculator c(layout, { { "theme", theme.key }, { "history", all }, { "expression", all }, { "bits", all } }, percent ? std::atoi(percent) : 100);
        SetWindowPos(c.window.window(), HWND_TOPMOST, 10, 10, 0, 0, SWP_NOSIZE);
        c.type("1/3*3=2*(3+4)=5*6+1234,5");
        c.click(IDC_BUTTON_MS);
        for (int i = 0; i < 30; i++) { Sleep(10); c.pump(); }
        RedrawWindow(c.window.window(), nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME | RDW_UPDATENOW);
        c.pump();
        RECT r;
        GetWindowRect(c.window.window(), &r);
        const Picture picture(r.right - r.left, r.bottom - r.top, [&](HDC dc, RECT all) {
            HDC screen = GetDC(nullptr);
            BitBlt(dc, 0, 0, all.right, all.bottom, screen, r.left, r.top, SRCCOPY);
            ReleaseDC(nullptr, screen);
        });
        BITMAPFILEHEADER head { 0x4D42, DWORD(54 + picture.pixels.size() * 4), 0, 0, 54 };
        BITMAPINFOHEADER info { sizeof info, picture.width, -picture.height, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
        if (FILE *f = std::fopen((std::string(directory) + "/" + theme.key + "-" + std::to_string(layout) + ".bmp").c_str(), "wb")) {
            std::fwrite(&head, 14, 1, f); std::fwrite(&info, 40, 1, f); std::fwrite(picture.pixels.data(), 4, picture.pixels.size(), f);
            std::fclose(f);
        }
    }
}

int main(int argc, char **argv)
{
    const Drawing drawing;
    return Catch::Session().run(argc, argv);
}
