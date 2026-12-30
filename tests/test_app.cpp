// Behaviour of the window without a window library: the calculator talks to a fake window, clipboard and settings.
#include "app.h"
#include "constants.h"
#include "layout.h"
#include "calc_core.h"
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

using namespace calc32;

namespace {
// Ocean is not in the files of the languages
const std::vector<Theme> someThemes = { { "light", "Light" }, { "classic", "Classic" }, { "dark", "Dark" }, { "ocean", "Ocean" } };
const int themeCount = int(someThemes.size());

struct FakeWindow : Window {
    Events *events = nullptr;
    std::vector<Theme> available = someThemes;
    std::string theme, about, selection, question;
    bool answer = false;
    int restarts = 0, scale = 0;                // scale: 0 if it changes only by a restart
    Page main, statistics;
    std::vector<Menu> menu;
    State state;
    bool statisticsOpen = false;
    int row = -1, builds = 0, statisticsBuilds = 0, menuBuilds = 0, focused = 0;
    Form active = Form::Main;
    std::vector<int> flashed;

    void setEvents(Events *e) override { events = e; }
    std::vector<Theme> themes() const override { return available; }
    void setTheme(const std::string &key) override { theme = key; }
    void buildForm(Form form, const Page &page) override
    {
        if (form == Form::Main) { main = page; builds++; }
        else { CHECK_FALSE(statisticsOpen); statistics = page; statisticsOpen = true; statisticsBuilds++; }
        active = form;
    }
    void closeStatistics() override { statisticsOpen = false; }
    void activateForm(Form form) override { active = form; }
    void focusKeys() override { focused++; }
    void buildMenu(const std::vector<Menu> &m) override { menu = m; menuBuilds++; }
    void showState(const State &s) override { state = s; }
    void flashButton(int id) override { flashed.push_back(id); }
    void showAbout(const std::string &name, const std::string &version, const std::string &text) override { about = name + " " + version + "\n" + text; }
    bool ask(const std::string &, const std::string &text, const std::string &yes, const std::string &no) override
    {
        question = text + "|" + yes + "|" + no;
        return answer;
    }
    bool setScale(int percent) override { if (scale) scale = percent; return scale != 0; }
    void restart() override { restarts++; events->closed(Form::Main); }
    std::string selectedText() const override { return selection; }
    int selectedRow() const override { return row; }
};
struct FakeClipboard : Clipboard {
    std::string contents;
    mutable int asked = 0;
    bool hasText() const override { asked++; return !contents.empty(); }
    std::string text() const override { return contents; }
    void setText(const std::string &t) override { contents = t; }
};
struct FakeSettings : Settings {
    std::map<std::string, std::string> saved;
    std::string value(const std::string &key) const override { auto i = saved.find(key); return i == saved.end() ? "" : i->second; }
    void setValue(const std::string &key, const std::string &value) override { saved[key] = value; }
};

const Language &language(bool russian) { return *findLanguage(russian ? "ru" : "en"); }
bool isError(const std::string &shown) { return std::any_of(languages().begin(), languages().end(), [&shown](const Language &l) { return shown == l("error"); }); }
const int languageCount = int(languages().size());

// The calculator and its fake surroundings; the scenarios only do what a user can do
struct Calculator {
    FakeWindow window;
    FakeClipboard clipboard;
    FakeSettings settings;
    App app;

    explicit Calculator(int layout = LAYOUT_STANDARD, std::map<std::string, std::string> saved = {}, const std::string &language = "ru")
        : app(window, clipboard, settings, { ",", "\xC2\xA0", language, "Toolkit 1.0" })
    {
        settings.saved = saved;
        settings.saved.insert({ "layout", std::to_string(layout) });
        app.start();
    }
    std::string lcd() const { return window.state.at(IDC_TEXT_OUTPUT).text; }
    bool key(int code, bool repeat = false) { KeyPress k; k.key = code; k.repeat = repeat; return window.events->key(k); }
    void type(const std::string &text) { for (char c : text) { KeyPress k; k.ch = c; window.events->key(k); } }
    void press(int id)
    {
        INFO("button " << id);
        const ItemState &s = window.state.at(id);
        REQUIRE((s.enabled && s.visible));
        window.events->command(id);
    }
    static const Menu *find(const std::vector<Menu> &items, const std::string &start)
    {
        for (const Menu &m : items) {
            std::string text = m.text;
            text.erase(std::remove(text.begin(), text.end(), '&'), text.end());
            if (m.id && text.compare(0, start.size(), start) == 0) return &m;
            if (const Menu *found = find(m.items, start)) return found;
        }
        return nullptr;
    }
    bool inMenu(const std::string &start) const { return find(window.menu, start); }
    void choose(const std::string &start)               // a menu item
    {
        INFO("menu item " << start);
        const Menu *m = find(window.menu, start);
        REQUIRE(m);
        window.events->command(m->id);
    }
    void pick(int combo, const std::string &name)       // a line of a list
    {
        INFO("list line " << name);
        const std::vector<std::string> list = window.state.at(combo).list;
        const auto i = std::find(list.begin(), list.end(), name);
        REQUIRE(i != list.end());
        window.events->choose(combo, int(i - list.begin()));
    }
    std::string picked(int combo) const { const ItemState &s = window.state.at(combo); return s.list.at(size_t(s.current)); }
    bool enabled(int id) const { return window.state.at(id).enabled; }
    bool visible(int id) const { return window.state.at(id).visible; }
    bool checked(int id) const { return window.state.at(id).checked; }
    std::set<int> chosen() const                        // the checked items of the menus
    {
        std::set<int> ids;
        for (const auto &i : window.state) if (i.second.checked) ids.insert(i.first);
        for (const Control &control : window.main.controls) ids.erase(control.id);
        return ids;
    }
};
}

TEST_CASE("start")
{
    SECTION("the first time") {
        FakeWindow w; FakeClipboard c; FakeSettings s;
        App app(w, c, s, { ".", ",", "en_US", "" });
        app.start();
        CHECK(core_layout() == LAYOUT_STANDARD);
        CHECK(w.theme == "light");
        CHECK(w.state.at(IDC_TEXT_OUTPUT).text == "0.");
        CHECK(w.state.at(IDC_BUTTON_DOT).text == ".");
        CHECK(w.menu.at(1).text == "&View");
        CHECK_FALSE(w.state.at(IDM_VIEW_GROUP).checked);
        CHECK(w.main.title == "Calc32");
    }
    SECTION("the window can live longer than the calculator") {
        FakeWindow w; FakeClipboard c; FakeSettings s;
        { App app(w, c, s, { ".", ",", "en_US", "" }); CHECK(w.events == &app); }
        CHECK(w.events == nullptr);
    }
    SECTION("with saved settings") {
        Calculator c(LAYOUT_SCIENTIFIC, { { "theme", "dark" }, { "language", "en" }, { "UseSep", "true" } });
        CHECK(core_layout() == LAYOUT_SCIENTIFIC);
        CHECK(c.window.theme == "dark");
        CHECK(c.inMenu("Scientific"));
        CHECK(c.checked(IDM_VIEW_GROUP));
        CHECK(c.checked(IDM_THEME_FIRST + 2));
        CHECK_FALSE(c.checked(IDM_THEME_FIRST));
        CHECK(c.checked(IDM_LANGUAGE_FIRST + 1));
    }
    SECTION("digits are not grouped if saved so") {
        for (const char *no : { "false", "0", "" }) {
            Calculator c(LAYOUT_STANDARD, { { "UseSep", no } });
            CHECK_FALSE(c.checked(IDM_VIEW_GROUP));
        }
        Calculator c(LAYOUT_STANDARD, { { "UseSep", "1" } });
        CHECK(c.checked(IDM_VIEW_GROUP));
    }
    SECTION("with damaged settings") {
        Calculator c(77, { { "theme", "no such theme" }, { "language", "xx" } });
        CHECK(core_layout() == LAYOUT_RPN);                 // the last one
        CHECK(c.window.theme == "light");
        CHECK(c.checked(IDM_LANGUAGE_FIRST));               // as in the system
        CHECK(c.inMenu("Обычный"));
    }
}

// With the mouse one goes by what is written on the buttons
TEST_CASE("the captions")
{
    using Lines = std::vector<std::pair<const char *, const char *>>;       // what to press, what is shown then
    const Lines all = {
        { "7 8 9 4 5 6 1 2 3 0", "7894561230," }, { "1 2 , 5 * 8 =", "100," }, { "6 + 3 =", "9," }, { "6 - 3 =", "3," }, { "6 / 3 =", "2," },
        { "4 1/x", "0,25" }, { "5 +/-", "-5," }, { "1 2 Back", "1," }, { "6 + 3 CE 4 =", "10," }, { "7 C", "0," },
        { "5 MS C MR", "5," }, { "5 MS 2 M+ MR", "7," }, { "5 MS MC 3 MR", "0," } };
    const Lines simple = { { "9 Sqrt", "3," }, { "2 0 0 + 1 0 % =", "220," } };
    const Lines scientific = {
        { "3 0 sin", "0,5" }, { "6 0 cos", "0,5" }, { "4 5 tan", "1," }, { "0 , 5 Inv sin", "30," }, { "1 Hyp sin", "1,1752..." }, { "1 0 ln", "2,3025..." },
        { "1 0 0 log", "2," }, { "3 x^2", "9," }, { "3 x^3", "27," }, { "2 x^y 3 =", "8," }, { "5 n!", "120," }, { "pi", "3,1415..." }, { "2 , 7 Int", "2," },
        { "1 , 5 dms", "1,3" }, { "5 F-E", "5,e+0" }, { "5 Exp 2", "5,e+2" }, { "2 * ( 3 + 4 ) =", "14," }, { "7 Mod 4 =", "3," }, { "6 And 3 =", "2," },
        { "6 Or 3 =", "7," }, { "6 Xor 3 =", "5," }, { "6 Lsh 3 =", "48," }, { "0 Not", "-1," },
        { "3 Dat 5 Dat Ave", "4," }, { "Sum", "8," }, { "s", "1,4142..." },
        { "Hex A B C D E F", "ABCDEF" }, { "1 0 Hex", "A" }, { "1 0 Oct", "12" }, { "1 0 Bin", "1010" }, { "Hex F F Dec", "255," } };
    const Lines rpn = {
        { "7 8 9 4 5 6 1 2 3 0", "7894561230," }, { "1 2 , 5 Enter 8 *", "100," }, { "6 Enter 3 + 4 -", "5," }, { "6 Enter 3 /", "2," }, { "4 1/x", "0,25" },
        { "5 +/-", "-5," }, { "1 2 Back", "1," }, { "6 Enter 3 CE 4 +", "10," }, { "2 Enter 5 Swap -", "3," }, { "2 Enter 5 Drop", "2," },
        { "2 0 0 Enter 1 0 % +", "220," }, { "2 Enter 3 y^x", "8," }, { "8 Enter 3 Inv y^x", "2," }, { "5 MS MC C 3 M+ MR", "3," }, { "3 0 sin", "0,5" },
        { "6 0 cos", "0,5" }, { "4 5 tan", "1," }, { "1 Hyp sin", "1,1752..." }, { "1 0 ln", "2,3025..." }, { "1 0 0 log", "2," }, { "3 x^2", "9," },
        { "3 x^3", "27," }, { "5 n!", "120," }, { "2 pi *", "6,2831..." }, { "2 , 7 Int", "2," }, { "1 , 5 dms", "1,3" }, { "5 F-E", "5,e+0" }, { "5 Exp 2", "5,e+2" },
        { "7 Enter 4 Mod", "3," }, { "6 Enter 3 And", "2," }, { "6 Enter 3 Or", "7," }, { "6 Enter 3 Xor", "5," }, { "6 Enter 3 Lsh", "48," }, { "0 Not", "-1," },
        { "3 Dat 5 Dat Ave", "4," }, { "Sum", "8," }, { "s", "1,4142..." }, { "Hex A B C D E F", "ABCDEF" }, { "1 0 Oct", "12" }, { "1 0 Bin", "1010" }, { "Hex F F Dec", "255," } };
    const Lines russian = {
        { "Радианы pi cos", "-1," }, { "Грады 1 0 0 sin", "1," }, { "Градусы 9 0 sin", "1," }, { "Hex 8_байт 0 Not", "FFFFFFFFFFFFFFFF" },
        { "Hex 4_байт 0 Not", "FFFFFFFF" }, { "Hex 2_байт 0 Not", "FFFF" }, { "Hex 1_байт 0 Not", "FF" } };
    const Lines english = {
        { "Radians pi cos", "-1," }, { "Gradians 1 0 0 sin", "1," }, { "Degrees 9 0 sin", "1," }, { "Hex Qword 0 Not", "FFFFFFFFFFFFFFFF" },
        { "Hex Dword 0 Not", "FFFFFFFF" }, { "Hex Word 0 Not", "FFFF" }, { "Hex Byte 0 Not", "FF" } };
    const Lines conversion[] = { { { "3 Convert", "3," } }, { { "3 Конвертировать", "3," } } };

    for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool inRussian : { false, true }) {
        Calculator c(layout, {}, inRussian ? "ru" : "en");
        std::set<int> pressed;
        auto button = [](const Control &control) { return control.kind == Kind::Button || control.kind == Kind::Radio || control.kind == Kind::Check; };
        auto press = [&](std::string caption) {
            std::replace(caption.begin(), caption.end(), '_', ' ');
            for (const Control &control : c.window.main.controls) {         // in Hex the first C is the digit
                if (!button(control) || c.window.state.at(control.id).text != caption || !c.enabled(control.id) || !c.visible(control.id)) continue;
                pressed.insert(control.id);
                c.window.events->command(control.id);
                return;
            }
            FAIL("no button " << caption);
        };
        auto check = [&](const Lines &lines) {
            for (const auto &line : lines) {
                INFO("mode " << layout << ": " << line.first);
                if (layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN) c.window.events->command(IDC_RADIO_DEC);
                c.window.events->command(IDC_BUTTON_CANC);
                std::istringstream captions(line.first);
                for (std::string caption; captions >> caption; ) {
                    if (caption == "Dat" && !c.window.statisticsOpen) press("Sta");
                    press(caption);
                }
                const std::string result = line.second;
                CHECK(c.lcd().substr(0, result.find("...")) == result.substr(0, result.find("...")));
            }
        };
        if (layout == LAYOUT_RPN) check(rpn);
        else {
            check(all);
            check(layout == LAYOUT_SCIENTIFIC ? scientific : simple);
        }
        if (layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN) check(inRussian ? russian : english);
        if (layout == LAYOUT_CONVERSION) check(conversion[inRussian]);
        for (const Control &control : c.window.main.controls) {
            INFO("mode " << layout << ": " << control.text);
            if (button(control)) CHECK(pressed.count(control.id));          // all were pressed
        }
    }

    for (bool inRussian : { false, true }) {
        Calculator c(LAYOUT_SCIENTIFIC, {}, inRussian ? "ru" : "en");
        auto press = [&c](const std::string &caption) {
            for (const Control &control : c.window.statistics.controls) if (control.text == caption) { c.window.events->command(control.id); return; }
            FAIL("no button " << caption);
        };
        c.press(IDC_BUTTON_STA);
        c.type("3"); c.press(IDC_BUTTON_DAT);
        c.type("5"); c.press(IDC_BUTTON_DAT);
        CHECK(c.window.active == Form::Statistics);
        press("RET");  CHECK(c.window.active == Form::Main);
        c.window.row = 0;
        press("LOAD"); CHECK(c.lcd() == "3,");
        press("CD");   CHECK(c.window.state.at(IDC_LIST_STAT).list == std::vector<std::string> { "5" });
        press("CAD");  CHECK(c.window.state.at(IDC_LIST_STAT).list.empty());
    }
}

TEST_CASE("buttons")
{
    Calculator c;
    for (int id : { IDC_BUTTON_1, IDC_BUTTON_2, IDC_BUTTON_DOT, IDC_BUTTON_5, IDC_BUTTON_MULT, IDC_BUTTON_8, IDC_BUTTON_EQU }) c.press(id);
    CHECK(c.lcd() == "100,");
    c.press(IDC_BUTTON_MS);
    CHECK(c.window.state.at(IDC_TEXT_MEMORY).text == "M");
    c.type("1/0=");
    CHECK(c.lcd() == "Ошибка");
    CHECK(c.window.flashed.size() == 4);                    // only the keyboard shows buttons as pressed
}

TEST_CASE("keyboard")
{
    Calculator c;
    c.type("12,5*8");  c.key(CORE_KEY_RETURN);  CHECK(c.lcd() == "100,");
    c.key(CORE_KEY_ESCAPE);                     CHECK(c.lcd() == "0,");
    c.type("99");      c.key(CORE_KEY_BACK);    CHECK(c.lcd() == "9,");
    c.type("@");                                CHECK(c.lcd() == "3,");
    c.key(CORE_KEY_F9);                         CHECK(c.lcd() == "-3,");
    CHECK(c.window.flashed.back() == IDC_BUTTON_SIGN);
    CHECK_FALSE(c.key(CORE_KEY_F12));                       // unused in this mode: left to the window
    CHECK_FALSE(c.key(0));

    SECTION("keys that are held down") {
        for (char digit : { '9', '0', '5' }) {
            c.key(CORE_KEY_ESCAPE);
            KeyPress held; held.ch = digit; held.repeat = true;
            for (int i = 0; i < 2; i++) c.window.events->key(held);
            CHECK(c.lcd() == (digit == '0' ? std::string("0,") : std::string(2, digit) + ","));     // digits repeat
        }
        KeyPress zero; zero.ch = '0'; zero.repeat = true;
        c.window.events->key(zero);
        CHECK(c.lcd() == "550,");
        for (int i = 0; i < 2; i++) c.key(CORE_KEY_BACK, true);
        CHECK(c.lcd() == "5,");                             // so does Backspace
        c.type("+");
        KeyPress equals; equals.ch = '=';
        c.window.events->key(equals);
        CHECK(c.lcd() == "10,");
        equals.repeat = true;
        CHECK(c.window.events->key(equals));                // used, but nothing happens
        CHECK(c.lcd() == "10,");
        c.choose("Инженерный");
        KeyPress open; open.ch = '(';
        for (int i = 0; i < 3; i++) { c.window.events->key(open); open.repeat = true; }
        CHECK(c.window.state.at(IDC_TEXT_PARENT).text == "(=1");
    }
}

// The table from the help of the Windows XP calculator. Modes: S standard, C conversion, D scientific with Dec, H Hex, O Oct, B Bin.
// *: only while the statistics window is open
TEST_CASE("every key")
{
    static const struct { const char *keys; int code; const char *ctrl; int id; const char *modes; } table[] = {
        { "0", 0, "", IDC_BUTTON_0, "SCDHOB" },     { "1", 0, "", IDC_BUTTON_1, "SCDHOB" },     { "2", 0, "", IDC_BUTTON_2, "SCDHO" },
        { "3", 0, "", IDC_BUTTON_3, "SCDHO" },      { "4", 0, "", IDC_BUTTON_4, "SCDHO" },      { "5", 0, "", IDC_BUTTON_5, "SCDHO" },
        { "6", 0, "", IDC_BUTTON_6, "SCDHO" },      { "7", 0, "", IDC_BUTTON_7, "SCDHO" },      { "8", 0, "", IDC_BUTTON_8, "SCDH" },
        { "9", 0, "", IDC_BUTTON_9, "SCDH" },       { "aA", 0, "", IDC_BUTTON_A, "H" },         { "bB", 0, "", IDC_BUTTON_B, "H" },
        { "cC", 0, "", IDC_BUTTON_C, "H" },         { "dD", 0, "", IDC_BUTTON_D, "H" },         { "eE", 0, "", IDC_BUTTON_E, "H" },
        { "fF", 0, "", IDC_BUTTON_F, "H" },         { ".,", 0, "", IDC_BUTTON_DOT, "SCD" },     { "+", 0, "", IDC_BUTTON_ADD, "SCDHOB" },
        { "-", 0, "", IDC_BUTTON_SUB, "SCDHOB" },   { "*", 0, "", IDC_BUTTON_MULT, "SCDHOB" },  { "/", 0, "", IDC_BUTTON_DIV, "SCDHOB" },
        { "=", 0, "", IDC_BUTTON_EQU, "SCDHOB" },   { "%", 0, "", IDC_BUTTON_PERCENT, "SC" },   { "%", 0, "", IDC_BUTTON_MOD, "DHOB" },
        { "@", 0, "", IDC_BUTTON_SQRT, "SC" },      { "@", 0, "", IDC_BUTTON_Xe2, "DHOB" },     { "rR", 0, "", IDC_BUTTON_RX, "SCD" },
        { "(", 0, "", IDC_BUTTON_LEFTPAR, "DHOB" }, { ")", 0, "", IDC_BUTTON_RIGHTPAR, "DHOB" }, { "&", 0, "", IDC_BUTTON_AND, "DHOB" },
        { "|", 0, "", IDC_BUTTON_OR, "DHOB" },      { "^", 0, "", IDC_BUTTON_XOR, "DHOB" },     { "<", 0, "", IDC_BUTTON_LSH, "DHOB" },
        { "~", 0, "", IDC_BUTTON_NOT, "DHOB" },     { ";", 0, "", IDC_BUTTON_INT, "D" },        { "hH", 0, "", IDC_CHECK_HYP, "DHOB" },
        { "iI", 0, "", IDC_CHECK_INV, "DHOB" },     { "lL", 0, "", IDC_BUTTON_LOG, "D" },       { "mM", 0, "", IDC_BUTTON_DMS, "D" },
        { "nN", 0, "", IDC_BUTTON_LN, "D" },        { "pP", 0, "", IDC_BUTTON_PI, "D" },        { "sS", 0, "", IDC_BUTTON_SIN, "D" },
        { "oO", 0, "", IDC_BUTTON_COS, "D" },       { "tT", 0, "", IDC_BUTTON_TAN, "D" },       { "vV", 0, "", IDC_BUTTON_FE, "D" },
        { "xX", 0, "", IDC_BUTTON_EXP, "D" },       { "yY", 0, "", IDC_BUTTON_XeY, "DHOB" },    { "#", 0, "", IDC_BUTTON_Xe3, "DHOB" },
        { "!", 0, "", IDC_BUTTON_NF, "DHOB" },
        { "", 0, "M", IDC_BUTTON_MS, "SCDHOB" },    { "", 0, "R", IDC_BUTTON_MR, "SCDHOB" },    { "", 0, "P", IDC_BUTTON_MP, "SCDHOB" },
        { "", 0, "L", IDC_BUTTON_MC, "SCDHOB" },    { "", 0, "S", IDC_BUTTON_STA, "DHOB" },     { "", 0, "A", IDC_BUTTON_AVE, "*DHOB" },
        { "", 0, "T", IDC_BUTTON_SUM, "*DHOB" },    { "", 0, "D", IDC_BUTTON_S, "*DHOB" },
        { "", CORE_KEY_INSERT, "", IDC_BUTTON_DAT, "*DHOB" },   { "", CORE_KEY_RETURN, "", IDC_BUTTON_EQU, "SCDHOB" },
        { "", CORE_KEY_ESCAPE, "", IDC_BUTTON_CANC, "SCDHOB" }, { "", CORE_KEY_DELETE, "", IDC_BUTTON_CE, "SCDHOB" },
        { "", CORE_KEY_BACK, "", IDC_BUTTON_BACK, "SCDHOB" },   { "", CORE_KEY_F9, "", IDC_BUTTON_SIGN, "SCDHOB" },
        { "", CORE_KEY_F5, "", IDC_RADIO_HEX, "DHOB" },         { "", CORE_KEY_F6, "", IDC_RADIO_DEC, "DHOB" },
        { "", CORE_KEY_F7, "", IDC_RADIO_OCT, "DHOB" },         { "", CORE_KEY_F8, "", IDC_RADIO_BIN, "DHOB" },
        { "", CORE_KEY_F2, "", IDC_RADIO_DEG, "D" },            { "", CORE_KEY_F3, "", IDC_RADIO_RAD, "D" },
        { "", CORE_KEY_F4, "", IDC_RADIO_GRAD, "D" },           { "", CORE_KEY_F12, "", IDC_RADIO_QWORD, "HOB" },
        { "", CORE_KEY_F2, "", IDC_RADIO_DWORD, "HOB" },        { "", CORE_KEY_F3, "", IDC_RADIO_WORD, "HOB" },
        { "", CORE_KEY_F4, "", IDC_RADIO_BYTE, "HOB" },
    };
    const std::string all = "SCDHOB";
    for (char mode : all) for (bool statistics : { false, true }) {
        if (statistics && (mode == 'S' || mode == 'C')) continue;
        std::map<std::tuple<int, int, bool>, int> expected;             // code, character, with Ctrl -> the button
        for (const auto &t : table) {
            const std::string modes = t.modes;
            if (modes.find(mode) == std::string::npos || (modes[0] == '*' && !statistics)) continue;
            if (t.code) expected[{ t.code, 0, false }] = t.id;
            for (const char *p = t.keys; *p; p++) expected[{ 0, *p, false }] = t.id;
            for (const char *p = t.ctrl; *p; p++) expected[{ 0, *p, true }] = t.id;
        }
        std::vector<std::tuple<int, int, bool>> keys;
        for (int ch = 32; ch < 127; ch++) keys.push_back({ 0, ch, false });
        for (int ch = 'A'; ch <= 'Z'; ch++) keys.push_back({ 0, ch, true });
        for (int code : { 0, 1, 9, 13, 8, 27, 32, 45, 46, 112 }) keys.push_back({ code, 0, false });
        for (int code = CORE_KEY_F2; code <= CORE_KEY_F12; code++) keys.push_back({ code, 0, false });
        for (const auto &k : keys) {
            const auto i = expected.find(k);
            Calculator c(mode == 'S' ? LAYOUT_STANDARD : mode == 'C' ? LAYOUT_CONVERSION : LAYOUT_SCIENTIFIC);
            if (mode == 'H') c.press(IDC_RADIO_HEX);
            if (mode == 'O') c.press(IDC_RADIO_OCT);
            if (mode == 'B') c.press(IDC_RADIO_BIN);
            if (statistics) c.press(IDC_BUTTON_STA);
            CAPTURE(mode, statistics, std::get<0>(k), std::get<1>(k), std::get<2>(k));
            const std::string before = c.lcd();
            const State old = c.window.state;
            KeyPress press;
            press.key = std::get<0>(k);
            press.ch = char(std::get<1>(k));
            press.ctrl = std::get<2>(k);
            const bool used = c.window.events->key(press);
            if (press.ctrl && (press.ch == 'H' || press.ch == 'E' || press.ch == 'B')) { CHECK(used); continue; }   // the panels
            if (i == expected.end()) {
                CHECK(c.window.flashed.empty());
                CHECK(c.lcd() == before);
            } else {
                CHECK(used);
                REQUIRE(c.window.flashed.size() == 1);
                CHECK(c.window.flashed[0] == i->second);
                for (int id : { IDC_RADIO_HEX, IDC_RADIO_DEC, IDC_RADIO_OCT, IDC_RADIO_BIN, IDC_RADIO_DEG, IDC_RADIO_RAD, IDC_RADIO_GRAD,
                                IDC_RADIO_QWORD, IDC_RADIO_DWORD, IDC_RADIO_WORD, IDC_RADIO_BYTE, IDC_CHECK_INV, IDC_CHECK_HYP })
                    if (i->second == id) CHECK(c.checked(id));
            }
        }
    }
}

TEST_CASE("scientific mode")
{
    Calculator c(LAYOUT_SCIENTIFIC);
    c.type("30S");                    CHECK(c.lcd() == "0,5");
    c.key(CORE_KEY_ESCAPE);
    c.type("255"); c.key(CORE_KEY_F5); CHECK(c.lcd() == "FF");
    c.type("ab");                     CHECK(c.lcd() == "AB");
    CHECK_FALSE(c.enabled(IDC_BUTTON_SIN));
    CHECK(c.visible(IDC_RADIO_QWORD));
    CHECK_FALSE(c.visible(IDC_RADIO_DEG));
    CHECK(c.checked(IDC_RADIO_HEX));
    CHECK(c.checked(IDM_VIEW_HEX));
    CHECK(c.inMenu("8 байт"));
    CHECK_FALSE(c.inMenu("Градусы"));

    c.key(CORE_KEY_F8);               CHECK(c.lcd() == "10101011");
    CHECK_FALSE(c.enabled(IDC_BUTTON_2));
    const size_t flashes = c.window.flashed.size();
    c.type("2");                      CHECK(c.lcd() == "10101011");
    CHECK(c.window.flashed.size() == flashes);              // a disabled button does not look pressed
    c.key(CORE_KEY_F6);
    CHECK(c.enabled(IDC_BUTTON_SIN));
    CHECK(c.inMenu("Градусы"));

    c.key(CORE_KEY_ESCAPE);
    c.type("2(3");                    CHECK(c.window.state.at(IDC_TEXT_PARENT).text == "(=1");
    c.press(IDC_CHECK_INV);           CHECK(c.checked(IDC_CHECK_INV));
}

TEST_CASE("menu")
{
    Calculator c;
    c.choose("Инженерный");   CHECK(core_layout() == LAYOUT_SCIENTIFIC); CHECK(c.window.state.count(IDC_BUTTON_SIN));
    CHECK(c.checked(IDM_VIEW_SCIENTIFIC));
    CHECK_FALSE(c.checked(IDM_VIEW_STANDARD));
    const int builds = c.window.builds;
    c.choose("Двоичный");     CHECK(core_checked(IDC_RADIO_BIN));
    c.choose("2 байт");       CHECK(core_checked(IDC_RADIO_WORD));
    CHECK(c.window.builds == builds);                       // the number base does not recreate the window
    c.choose("Перевод");      CHECK(core_layout() == LAYOUT_CONVERSION);
    c.choose("Обычный");      CHECK(core_layout() == LAYOUT_STANDARD); CHECK_FALSE(c.window.state.count(IDC_BUTTON_SIN));

    c.type("1234567");
    c.choose("Группировать"); CHECK(c.lcd() == "1\xC2\xA0" "234\xC2\xA0" "567,"); CHECK(c.checked(IDM_VIEW_GROUP));
    c.choose("Группировать"); CHECK(c.lcd() == "1234567,");                   CHECK_FALSE(c.checked(IDM_VIEW_GROUP));

    CHECK_FALSE(c.inMenu("Вызов справки"));                 // there is no help file
    c.choose("О программе");
    CHECK(c.window.about.find("Calc32 " CALC_VERSION "\nКлассический калькулятор") == 0);
    CHECK(c.window.about.find("Toolkit 1.0") != std::string::npos);
    c.choose("English");
    c.choose("About");
    CHECK(c.window.about.find("Calc32 " CALC_VERSION "\nClassic calculator") == 0);
    CHECK(c.window.about.find("GNU LGPL 2.1 or later. Toolkit 1.0.") != std::string::npos);
}

// The menu that does not fit under the menu bar is moved by Wayland, and Qt loses the mouse: View must not grow
TEST_CASE("menu height")
{
    for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool decimal : { true, false }) for (bool russian : { false, true }) {
        const std::vector<Menu> bar = menuBar(layout, decimal, language(russian), someThemes);
        const bool constants = layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN;
        REQUIRE(bar.size() == (constants ? 5 : 4));
        const Menu &options = bar[bar.size() - 2];
        CHECK((bar[2].text == (russian ? "&Константы" : "&Constants")) == constants);
        CHECK(options.text == (russian ? "П&араметры" : "&Options"));
        CHECK(options.items.size() == 7);                    // three submenus, a separator, History, Expression line, Bits
        for (const Menu &menu : bar)
            CHECK(std::count_if(menu.items.begin(), menu.items.end(), [](const Menu &m) { return !m.text.empty(); }) <= 13);
    }
}

// The letter after "&", small ones and capitals are the same key: "D&word" and "&Word" are both "w"
static std::string accessKey(const std::string &text)
{
    const size_t i = text.find('&');
    if (i == std::string::npos) return "";
    const unsigned char c = text[i + 1], next = text[i + 2];
    if (c < 0x80) return std::string(1, char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
    if (c == 0xD0 && next >= 0x90 && next < 0xA0) return { char(0xD0), char(next + 0x20) };     // from "А" to "П"
    if (c == 0xD0 && next >= 0xA0 && next < 0xB0) return { char(0xD1), char(next - 0x20) };     // from "Р" to "Я"
    if (c == 0xC3 && next >= 0x80 && next < 0xA0) return { char(0xC3), char(next + 0x20) };     // from "À" to "Þ"
    return text.substr(i + 1, 2);
}

// Alt+V, D must not have two meanings
static void differentLetters(const std::vector<Menu> &items, const std::string &where)
{
    std::map<std::string, std::string> letters;
    for (const Menu &m : items) {
        const std::string letter = accessKey(m.text);
        if (!letter.empty()) {
            INFO(where << ": " << letter << " in " << letters[letter] << " and " << m.text);
            CHECK(letters[letter].empty());
            letters[letter] = m.text;
        }
        differentLetters(m.items, m.text);
    }
}

TEST_CASE("access keys of the menus")
{
    CHECK((accessKey("D&word") == accessKey("&Word") && accessKey("&Édit") == accessKey("d&é") && accessKey("&Ж") == accessKey("&ж")));
    for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool decimal : { true, false }) for (const Language &l : languages())
        differentLetters(menuBar(layout, decimal, l, someThemes), l.code() + ", menu bar");
}

// The files of shared/languages. English has every text; another language may have the same keys only, and here it must have all of them
TEST_CASE("the languages")
{
    const std::map<std::string, std::string> &english = findLanguage("en")->texts();
    std::set<std::string> names;
    std::vector<std::string> order;
    for (const Language &l : languages()) {
        INFO("language " << l.code());
        REQUIRE(l.texts().count("language"));
        order.push_back(l("language"));
        CHECK(names.insert(l("language")).second);
        for (const auto &t : english) {
            INFO("text " << t.first);
            CHECK(l.texts().count(t.first));
            const std::string text = l(t.first);
            CHECK(std::count(text.begin(), text.end(), '\n') == std::count(t.second.begin(), t.second.end(), '\n'));
            CHECK(std::count(text.begin(), text.end(), '&') == std::count(t.second.begin(), t.second.end(), '&'));
            CHECK(text.find('\t') == std::string::npos);
        }
        for (const auto &t : l.texts()) { INFO("text " << t.first); CHECK((english.count(t.first) || t.first == "hex")); }
        // no key is without a text in the window
        for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool decimal : { true, false }) {
            std::vector<Menu> all = menuBar(layout, decimal, l, someThemes);
            std::vector<std::string> shown = { aboutText(l, "Qt") };
            const Page main = mainPage(layout, l, true, true, true), statistics = statisticsPage(l);
            for (const Page *page : { &main, &statistics }) { shown.push_back(page->title); for (const Control &c : page->controls) shown.push_back(c.text); }
            std::function<void(const std::vector<Menu> &)> collect = [&](const std::vector<Menu> &items) { for (const Menu &m : items) { shown.push_back(m.text); collect(m.items); } };
            collect(all);
            for (const std::string &text : shown) {
                INFO(text);
                for (const char *group : { "menu.", "theme.", "button.", "size.", "angle.", "convert.", "history.", "about.", "constant." }) CHECK(text.find(group) == std::string::npos);
            }
        }
    }
    CHECK(std::is_sorted(order.begin(), order.end()));
    CHECK((names.count("English") && names.count("Русский") && names.count("Français")));
}

TEST_CASE("the file of a language")
{
    const Language l("xx", "# comment = no\r\n\r\n  menu.copy =  A = B  \r\nerror = 1\\n2\\n3\nmenu.paste =\nno equals sign\n = no key\nbit=last");
    CHECK(l.code() == "xx");
    CHECK(l.texts() == std::map<std::string, std::string> { { "menu.copy", "A = B" }, { "error", "1\n2\n3" }, { "bit", "last" } });
    CHECK(l("menu.copy") == "A = B");
    CHECK(l("menu.paste") == "&Paste");                                     // there is no text: the English one
    CHECK(l("Sqrt") == "Sqrt");
    CHECK(l("") == "");
}

TEST_CASE("the language of the system")
{
    auto code = [](const char *name) { const Language *l = findLanguage(name); return l ? l->code() : ""; };
    CHECK((code("ru") == "ru" && code("ru_RU") == "ru" && code("ru_UA") == "ru" && code("fr_CA") == "fr" && code("en_GB") == "en"));
    CHECK((code("C") == "" && code("") == "" && code("xx_YY") == "" && code("r") == "" && code("rus") == ""));
    const std::vector<Language> all = { { "en", "" }, { "pt_BR", "" }, { "pt_PT", "" } };
    auto among = [&all](const char *name) { return findLanguage(name, all)->code(); };
    CHECK((among("pt_BR") == "pt_BR" && among("pt_PT") == "pt_PT" && among("pt_AO") == "pt_BR" && among("pt") == "pt_BR"));
    const struct { const char *system, *view; } starts[] = { { "ru_RU", "В&ид" }, { "fr_FR", "&Affichage" }, { "en_US", "&View" }, { "de_DE", "&View" }, { "C", "&View" }, { "", "&View" } };
    for (const auto &start : starts) {
        Calculator c(LAYOUT_STANDARD, {}, start.system);
        INFO("system " << start.system);
        CHECK(c.window.menu.at(1).text == start.view);
        CHECK(c.checked(IDM_LANGUAGE_FIRST));
    }
    Calculator c(LAYOUT_STANDARD, { { "language", "fr" } });
    c.type("1/0=");
    CHECK(c.lcd() == "Erreur");
    c.choose("Scientifique");
    c.choose("Русский");
    CHECK(c.settings.saved["language"] == "ru");
}

TEST_CASE("letters with accents are sorted as those without")
{
    CHECK(plainLetters("ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖ×ØÙÚÛÜÝÞß") == "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTs");
    CHECK(plainLetters("àáâãäåæçèéêëìíîïðñòóôõö÷øùúûüýþÿ") == "aaaaaaaceeeeiiiidnooooo/ouuuuyty");
    CHECK(plainLetters("Énergie, Ёлка, œ") == "Energie, Ёлка, œ");
    CHECK(plainLetters("\xC3") == "\xC3");
}

// A keyboard that is not Latin: the letters at the places of A to F type the digits of Hex, and nothing anywhere else
TEST_CASE("the digits A to F on a Russian keyboard")
{
    const char *const letters[] = { "Ф", "И", "С", "В", "У", "А" };
    for (const char *interfaceLanguage : { "ru", "en", "fr" }) {            // the keyboard is another matter
        Calculator c(LAYOUT_SCIENTIFIC, {}, interfaceLanguage);
        auto letter = [&c](const std::string &s, bool repeat = false) { KeyPress k; k.letter = s; k.repeat = repeat; return c.window.events->key(k); };
        for (int base : { IDC_RADIO_DEC, IDC_RADIO_OCT, IDC_RADIO_BIN }) {
            c.press(base);
            for (const char *s : letters) { CHECK_FALSE(letter(s)); CHECK(c.lcd().substr(0, 1) == "0"); }
        }
        c.press(IDC_RADIO_HEX);
        for (const char *s : letters) CHECK(letter(s));
        CHECK(c.lcd() == "ABCDEF");
        for (const char *s : { "Г", "Ж", "Ё", "É", "ф", "ФИ", "Φ" }) CHECK_FALSE(letter(s));
        CHECK(letter("Ф", true));                                           // held down: the same as with "A"
        const std::string held = c.lcd();
        c.key(CORE_KEY_ESCAPE);
        c.type("ABCDEF");
        KeyPress a; a.ch = 'A'; a.repeat = true;
        c.window.events->key(a);
        CHECK(c.lcd() == held);
    }
    for (int layout : { LAYOUT_STANDARD, LAYOUT_CONVERSION }) {
        Calculator c(layout);
        for (const char *s : letters) { KeyPress k; k.letter = s; CHECK_FALSE(c.window.events->key(k)); }
        CHECK(c.lcd() == "0,");
    }
    const Language other("xx", "hex = И Ф");                               // the interface comes first
    CHECK((hexDigit("И", other) == 'A' && hexDigit("Ф", other) == 'B' && hexDigit("А", other) == 'F' && hexDigit("", other) == 0));
}

static void collect(const std::vector<Menu> &items, std::vector<Menu> &all)
{
    for (const Menu &m : items) { all.push_back(m); collect(m.items, all); }
}

TEST_CASE("the items of the menus")
{
    using Texts = std::pair<std::string, std::string>;                                      // English, Russian
    std::map<int, Texts> texts = {
        { IDM_EDIT_COPY, { "&Copy\tCtrl+C", "&Копировать\tCtrl+C" } },      { IDM_EDIT_PASTE, { "&Paste\tCtrl+V", "Вст&авить\tCtrl+V" } },
        { IDM_VIEW_STANDARD, { "S&tandard", "&Обычный" } },                 { IDM_VIEW_SCIENTIFIC, { "&Scientific", "&Инженерный" } },
        { IDM_VIEW_RPN, { "Scientific RP&N", "Инженерный &RPN" } },
        { IDM_VIEW_CONVERSION, { "&Conversion", "П&еревод величин" } },     { IDM_VIEW_GROUP, { "Group d&igits", "Группировать &цифры" } },
        { IDM_VIEW_HEX, { "&Hex\tF5", "&Шестнадцатеричный\tF5" } },         { IDM_VIEW_DEC, { "&Decimal\tF6", "&Десятичный\tF6" } },
        { IDM_VIEW_OCT, { "&Octal\tF7", "&Восьмеричный\tF7" } },            { IDM_VIEW_BIN, { "&Binary\tF8", "Двои&чный\tF8" } },
        { IDM_VIEW_DEG, { "D&egrees\tF2", "&Градусы\tF2" } },               { IDM_VIEW_RAD, { "&Radians\tF3", "Радиа&ны\tF3" } },
        { IDM_VIEW_GRAD, { "&Gradians\tF4", "Гр&ады\tF4" } },               { IDM_VIEW_QWORD, { "&Qword\tF12", "&8 байт\tF12" } },
        { IDM_VIEW_DWORD, { "Dwo&rd\tF2", "&4 байт\tF2" } },                { IDM_VIEW_WORD, { "&Word\tF3", "&2 байт\tF3" } },
        { IDM_VIEW_BYTE, { "B&yte\tF4", "&1 байт\tF4" } },                  { IDM_HELP_ABOUT, { "&About Calc32", "&О программе" } },
        { IDM_HISTORY, { "&History\tCtrl+H", "&Журнал\tCtrl+H" } },         { IDM_EXPRESSION, { "&Expression line\tCtrl+E", "&Строка выражения\tCtrl+E" } },
        { IDM_BITS, { "&Bits of the number\tCtrl+B", "&Биты числа\tCtrl+B" } },
        { IDM_LANGUAGE_FIRST, { "Same as system", "Как в системе" } },      { IDM_LANGUAGE_FIRST + 1, { "English", "English" } } };
    for (int i = 1; i <= languageCount; i++) texts[IDM_LANGUAGE_FIRST + i] = { languages()[i - 1]("language"), languages()[i - 1]("language") };
    const Texts themeNames[] = { { "Light", "Светлая" }, { "Classic", "Классическая" }, { "Dark", "Тёмная" }, { "Ocean", "Ocean" } };
    const char *const scaleNames[] = { "100%", "125%", "150%", "200%" };
    REQUIRE((themeCount == 4 && scaleCount == 4));
    for (int i = 0; i < themeCount; i++) texts[IDM_THEME_FIRST + i] = themeNames[i];
    for (int i = 0; i < scaleCount; i++) texts[IDM_SCALE_FIRST + i] = { scaleNames[i], scaleNames[i] };
    const std::vector<Texts> withItems = { { "&Edit", "&Правка" }, { "&View", "В&ид" }, { "&Constants", "&Константы" }, { "&Options", "П&араметры" },
                                           { "&Help", "&Справка" }, { "&Theme", "&Тема" }, { "&Language", "&Язык" }, { "&Scale", "&Масштаб" } };

    for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool decimal : { true, false }) for (bool russian : { false, true }) {
        const std::vector<Menu> bar = menuBar(layout, decimal, language(russian), someThemes);
        const bool scientific = layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN;
        std::vector<Menu> all;
        std::set<int> ids;
        std::vector<std::string> titles, expected;
        for (const Menu &menu : bar) titles.push_back(menu.text);
        for (const Menu &m : bar[bar.size() - 2].items) if (!m.items.empty()) titles.push_back(m.text);
        for (const Texts &t : withItems) if (scientific || t.first != "&Constants") expected.push_back(russian ? t.second : t.first);
        CHECK(titles == expected);

        for (const Menu &menu : bar)                                                        // for the constants see below
            if (menu.text != withItems[2].first && menu.text != withItems[2].second) collect(menu.items, all);
        for (const Menu &m : all) {
            INFO("mode " << layout << ", " << (russian ? "Russian" : "English") << ": " << m.text);
            const bool group = !m.items.empty();
            CHECK(m.exclusive == group);                                                    // themes, languages, scales
            CHECK(m.checkable == (m.id && m.id != IDM_EDIT_COPY && m.id != IDM_EDIT_PASTE && m.id != IDM_HELP_ABOUT));
            if (!m.id) { CHECK(m.text.empty() == !group); continue; }                       // a separator
            CHECK(ids.insert(m.id).second);                                                 // only once
            REQUIRE(texts.count(m.id));
            CHECK(m.text == (russian ? texts[m.id].second : texts[m.id].first));
        }
        const std::set<int> angles = { IDM_VIEW_DEG, IDM_VIEW_RAD, IDM_VIEW_GRAD }, sizes = { IDM_VIEW_QWORD, IDM_VIEW_DWORD, IDM_VIEW_WORD, IDM_VIEW_BYTE },
                            bases = { IDM_VIEW_HEX, IDM_VIEW_DEC, IDM_VIEW_OCT, IDM_VIEW_BIN };
        for (const auto &t : texts) {
            INFO("mode " << layout << ": " << t.second.first);
            CHECK(bool(ids.count(t.first)) == (angles.count(t.first) ? scientific && decimal : sizes.count(t.first) ? scientific && !decimal
                                               : bases.count(t.first) ? scientific : true));
        }
        CHECK(bar.back().items.size() == 1);                                                // there is no help file
        for (const Control &c : mainPage(layout, language(russian), true, true, true).controls)       // the menu of the number and of the history
            for (const Menu &m : c.menu) {
                CHECK((!m.checkable && (m.id == IDM_EDIT_COPY || m.id == IDM_EDIT_PASTE)));
                CHECK(m.text == (russian ? texts[m.id].second : texts[m.id].first));
            }
    }
}

// "Hex\tF5": the key does what the item says, in both languages
TEST_CASE("the keys that the menus show")
{
    for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool decimal : { true, false }) for (bool russian : { false, true }) {
        Calculator c(layout, {}, language(russian).code());
        std::vector<Menu> all;
        collect(menuBar(layout, decimal, language(russian), someThemes), all);
        int keys = 0;
        for (int round = 0; round < 2; round++) for (const Menu &m : all) {         // twice: then another item of its group was chosen before
            const size_t tab = m.text.find('\t');
            if (tab == std::string::npos || m.id == IDM_EDIT_COPY || m.id == IDM_EDIT_PASTE) continue;       // these two belong to the window
            INFO("mode " << layout << ": " << m.text);
            const std::string name = m.text.substr(tab + 1);
            KeyPress press;
            press.ctrl = name.size() == 6 && name.compare(0, 5, "Ctrl+") == 0;
            if (press.ctrl) press.ch = name[5];
            else            press.key = CORE_KEY_F2 + std::stoi(name.substr(1)) - 2;
            const bool scientific = layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN, off = layout == LAYOUT_RPN && m.id == IDM_EXPRESSION;
            CHECK(c.window.state.at(m.id).enabled == !off);
            if (scientific) c.window.events->command(decimal ? IDM_VIEW_DEC : IDM_VIEW_HEX);
            const bool panel = m.id == IDM_HISTORY || m.id == IDM_EXPRESSION || m.id == IDM_BITS;
            const bool before = c.chosen().count(m.id);
            CHECK(c.window.events->key(press));
            CHECK(bool(c.chosen().count(m.id)) == (panel ? !before && !off : true));
            keys++;
        }
        CHECK(keys == 2 * (layout != LAYOUT_SCIENTIFIC && layout != LAYOUT_RPN ? 3 : decimal ? 10 : 11));
    }
}

// The values are checked against each other: most follow from the others
TEST_CASE("constants")
{
    Calculator c(LAYOUT_SCIENTIFIC, { { "expression", "true" }, { "history", "true" } });
    auto line = [&c] { return c.window.state.at(IDC_TEXT_OUTPUT).expression; };
    auto value = [&c](const std::string &item) {
        c.key(CORE_KEY_ESCAPE);
        c.choose(item);
        std::string s = c.lcd();
        std::replace(s.begin(), s.end(), ',', '.');
        double v = 0;
        REQUIRE(toDouble(s, &v));
        return v;
    };
    auto same = [](double a, double b, double error) { CAPTURE(a, b); CHECK(std::fabs(a / b - 1) < error); };
    const double PI = value("Число пи (π)"), light = value("Скорость света (c)"), h = value("Постоянная Планка (h)"),
        charge = value("Элементарный заряд (qₑ)"), k = value("Постоянная Больцмана (k)"), avogadro = value("Число Авогадро (Nₐ)"),
        permeability = value("Магнитная постоянная (μ₀)"), permittivity = value("Электрическая постоянная (ε₀)");
    same(PI, std::acos(-1.0), 1e-15);
    same(value("Число Эйлера (e)"), std::exp(1.0), 1e-15);
    same(value("Золотое сечение (φ)"), (1 + std::sqrt(5.0)) / 2, 1e-15);
    CHECK(light == 299792458);
    CHECK(h == 6.62607015e-34);
    CHECK(charge == 1.602176634e-19);
    CHECK(k == 1.380649e-23);
    CHECK(avogadro == 6.02214076e23);
    same(value("Универсальная газовая постоянная (R)"), k * avogadro, 1e-15);
    same(value("Постоянная Стефана - Больцмана (σ)"), 2 * std::pow(PI, 5) * std::pow(k, 4) / (15 * std::pow(h, 3) * light * light), 1e-14);
    same(value("Волновое сопротивление вакуума (Z₀)"), permeability * light, 1e-10);
    same(permeability * permittivity * light * light, 1, 1e-9);
    same(value("Постоянная тонкой структуры (α)"), charge * charge / (2 * permittivity * h * light), 1e-9);
    same(value("Атомная единица массы (u)"), 1e-3 / avogadro, 1e-8);
    CHECK(value("Гравитационная постоянная (G)") == 6.6743e-11);
    CHECK(value("Ускорение свободного падения (g)") == 9.80665);

    // every item in both languages: the display has the value, the expression the symbol. CODATA 2022, https://physics.nist.gov/constants
    static const struct { const char *english, *russian, *symbol, *shown; } table[] = {
        { "Mathematics", "Математика", "", "" },
        { "Pi", "Число пи", "π", "3,1415926535897932384626433832795" },
        { "Euler's number", "Число Эйлера", "e", "2,7182818284590452353602874713527" },
        { "Golden ratio", "Золотое сечение", "φ", "1,6180339887498948482045868343656" },
        { "Electromagnetism", "Электромагнетизм", "", "" },
        { "Speed of light", "Скорость света", "c", "299792458," },
        { "Elementary charge", "Элементарный заряд", "qₑ", "0,0000000000000000001602176634" },
        { "Impedance of vacuum", "Волновое сопротивление вакуума", "Z₀", "376,730313412" },
        { "Permeability of vacuum", "Магнитная постоянная", "μ₀", "0,00000125663706127" },
        { "Permittivity of vacuum", "Электрическая постоянная", "ε₀", "0,0000000000088541878188" },
        { "Elementary particles", "Элементарные частицы", "", "" },
        { "Planck constant", "Постоянная Планка", "h", "6,62607015e-34" },
        { "Elementary charge", "Элементарный заряд", "qₑ", "0,0000000000000000001602176634" },
        { "Fine-structure constant", "Постоянная тонкой структуры", "α", "0,0072973525643" },
        { "Thermodynamics", "Термодинамика", "", "" },
        { "Boltzmann constant", "Постоянная Больцмана", "k", "0,00000000000000000000001380649" },
        { "Atomic mass unit", "Атомная единица массы", "u", "1,66053906892e-27" },
        { "Molar gas constant", "Универсальная газовая постоянная", "R", "8,31446261815324" },
        { "Stefan-Boltzmann constant", "Постоянная Стефана - Больцмана", "σ", "5,6703744191844294539709967318892e-8" },
        { "Avogadro constant", "Число Авогадро", "Nₐ", "602214076000000000000000," },
        { "Gravitation", "Гравитация", "", "" },
        { "Gravitational constant", "Гравитационная постоянная", "G", "0,000000000066743" },
        { "Gravity of Earth", "Ускорение свободного падения", "g", "9,80665" } };
    for (bool russian : { false, true }) {
        c.choose(russian ? "Русский" : "English");
        const std::vector<Menu> groups = c.window.menu.at(2).items;
        size_t group = 0, item = 0;
        for (const auto &row : table) {
            const std::string name = russian ? row.russian : row.english, symbol = row.symbol;
            INFO(name);
            if (symbol.empty()) {                               // the next group
                CHECK((!group || item == groups[group - 1].items.size()));
                item = 0;
                CHECK((groups.at(group).id == 0 && groups[group].text == name));
                group++;
                continue;
            }
            const Menu m = groups.at(group - 1).items.at(item++);
            CHECK((m.text == name + " (" + symbol + ")" && !m.checkable));
            c.key(CORE_KEY_ESCAPE);
            c.type("2*");
            c.window.events->command(m.id);
            CHECK(c.lcd() == row.shown);
            CHECK(line() == "2 * " + symbol);
        }
        CHECK((group == groups.size() && item == groups.back().items.size()));
    }

    // a constant is an operand like any other
    c.key(CORE_KEY_ESCAPE);
    c.type("70*");
    c.choose("Скорость света");
    c.type("^2=");
    CHECK(line() == "70 * c Xor 2 =");
    c.key(CORE_KEY_ESCAPE);
    c.type("70*");
    c.choose("Скорость света");
    c.press(IDC_BUTTON_Xe2);
    c.type("=");
    CHECK(line() == "70 * sqr(c) =");
    CHECK(c.lcd() == "6291286251157723480,");
    CHECK(c.window.state.at(IDC_LIST_HISTORY).list.front() == "70 * sqr(c) =\n6291286251157723480");
    c.choose("Ускорение свободного падения");
    CHECK(line() == "g");
    c.type("(2");                                           // multiplies
    CHECK(line() == "g * (2");
    c.type(")=5");
    CHECK(c.lcd() == "5,");
    c.choose("Скорость света");                             // takes the place of a number that is being typed
    CHECK(line() == "c");
    c.type("3");
    CHECK(c.lcd() == "3,");
    c.key(CORE_KEY_ESCAPE);
    c.choose("Скорость света");
    c.key(CORE_KEY_BACK);
    CHECK(c.lcd() == "299792458,");
    c.press(IDC_BUTTON_SIGN);
    c.type("=");
    CHECK(c.lcd() == "-299792458,");
    c.choose("Число Эйлера");
    c.press(IDC_BUTTON_LN);
    CHECK(c.lcd() == "1,");
    c.key(CORE_KEY_ESCAPE);
    c.press(IDC_CHECK_INV);                                 // Inv is for the button only
    c.choose("Число пи");
    CHECK(c.lcd().substr(0, 6) == "3,1415");
    c.press(IDC_CHECK_INV);
    c.press(IDC_BUTTON_SIN);
    c.choose("Число пи");
    c.press(IDC_RADIO_RAD);
    c.press(IDC_BUTTON_SIN);
    CHECK(c.lcd() == "0,");

    c.type("1/0=");                                         // an error waits for C, as with the pi button
    c.choose("Скорость света");
    CHECK(c.lcd() == "Ошибка");
    c.key(CORE_KEY_ESCAPE);

    const Menu light2 = *Calculator::find(c.window.menu, "Скорость света");
    CHECK(c.enabled(light2.id));
    c.press(IDC_RADIO_HEX);                                 // only in Dec, as the pi button
    CHECK(!c.enabled(light2.id));
    c.type("A");
    c.choose("Скорость света");
    CHECK(c.lcd() == "A");
    c.press(IDC_RADIO_DEC);
    CHECK(c.enabled(light2.id));
    c.choose("Обычный");
    CHECK(!c.inMenu("Скорость света"));
}

TEST_CASE("clipboard")
{
    Calculator c;
    c.clipboard.contents = " \xC2\xA0" "1,5*4= \n";
    c.choose("Вставить");     CHECK(c.lcd() == "6,");
    c.choose("Копировать");   CHECK(c.clipboard.contents == "6");       // without the trailing separator
    c.type("0123,45");
    c.window.selection = "23,4";
    c.choose("Копировать");   CHECK(c.clipboard.contents == "23,4");
    c.window.selection = c.lcd();
    c.choose("Копировать");   CHECK(c.clipboard.contents == "123,45");

    c.type("+7");
    c.window.selection = c.lcd();
    CHECK(c.lcd() == "7,");
    c.choose("Копировать");   CHECK(c.clipboard.contents == "7");       // the whole number is selected
    c.window.selection = "";

    c.clipboard.contents = " \t\n\xC2\xA0";
    c.choose("Вставить");     CHECK(c.lcd() == "7,");                   // nothing to paste

    c.clipboard.asked = 0;
    c.clipboard.contents = "";
    c.type("1+2=");
    CHECK(c.clipboard.asked == 0);                          // not on every key press
    c.window.events->menuOpening();
    CHECK_FALSE(c.enabled(IDM_EDIT_PASTE));
    c.clipboard.contents = "7";
    c.window.events->menuOpening();
    CHECK(c.enabled(IDM_EDIT_PASTE));

    for (const Control &control : c.window.main.controls)
        if (control.kind == Kind::Display) {
            REQUIRE(control.menu.size() == 2);
            CHECK(control.menu[0].id == IDM_EDIT_COPY);
            CHECK(control.menu[1].id == IDM_EDIT_PASTE);
        }
    c.choose("Журнал");
    for (const Control &control : c.window.main.controls)
        if (control.kind == Kind::History) {
            REQUIRE(control.menu.size() == 1);
            CHECK(control.menu[0].id == IDM_EDIT_COPY);
        }
}

// Only what has a button in this mode; "%" and "@" are different buttons in the standard and in the scientific mode
TEST_CASE("pasting in different modes")
{
    static const struct { int layout; const char *text, *display; } table[] = {
        { LAYOUT_STANDARD, "200*10%", "20," },       { LAYOUT_STANDARD, "50%", "0," },              { LAYOUT_STANDARD, "9@", "3," },
        { LAYOUT_STANDARD, "200+10%-5=", "215," },
        { LAYOUT_STANDARD, "4r", "0,25" },           { LAYOUT_STANDARD, "30s", "30," },             { LAYOUT_STANDARD, "(2+3)*4=", "14," },
        { LAYOUT_STANDARD, "5!", "5," },             { LAYOUT_STANDARD, "1,5e3", "1,5e+3" },        { LAYOUT_STANDARD, "-7", "-7," },
        { LAYOUT_SCIENTIFIC, "(2+3)*4=", "20," },    { LAYOUT_SCIENTIFIC, "7%4=", "3," },           { LAYOUT_SCIENTIFIC, "9@", "81," },
        { LAYOUT_SCIENTIFIC, "30s", "0,5" },         { LAYOUT_CONVERSION, "12,5", "12,5" },         { LAYOUT_CONVERSION, "2+3=", "5," },
        { LAYOUT_CONVERSION, "30s", "30," },
    };
    for (const auto &t : table) {
        CAPTURE(t.layout, t.text);
        Calculator c(t.layout);
        c.clipboard.contents = t.text;
        c.choose("Вставить");
        CHECK(c.lcd() == t.display);
        CHECK(c.window.flashed.empty());                    // nobody has pressed them
    }
}

TEST_CASE("unit conversion")
{
    Calculator c(LAYOUT_CONVERSION);
    c.pick(IDC_COMBO_CATEGORY, "Длина");
    CHECK(c.picked(IDC_COMBO_FROM) == c.window.state.at(IDC_COMBO_FROM).list.front());
    c.pick(IDC_COMBO_FROM, "миля");
    c.pick(IDC_COMBO_TO, "километр");
    c.type("2");
    SECTION("convert") {
        const int focused = c.window.focused;
        c.press(IDC_BUTTON_CONVERT);
        CHECK(c.window.focused == focused + 1);
        CHECK(c.lcd() == "3,218688");
        CHECK_FALSE(c.window.statisticsOpen);
        c.choose("О программе");                            // only shows a window
        CHECK(c.lcd() == "3,218688");
    }
    SECTION("with all the digits, not only those shown") {
        c.key(CORE_KEY_ESCAPE);
        c.pick(IDC_COMBO_FROM, "ярд");
        c.pick(IDC_COMBO_TO, "фут");
        c.type("3r");                                       // a third of a yard
        c.press(IDC_BUTTON_CONVERT);
        CHECK(c.lcd() == "1,");
        c.type("5");                                        // a new number, not 15
        CHECK(c.lcd() == "5,");
    }
    SECTION("the same unit changes nothing") {
        c.pick(IDC_COMBO_TO, "миля");
        c.type("+");
        c.press(IDC_BUTTON_CONVERT);
        c.type("*3=");
        CHECK(c.lcd() == "6,");                             // 2 * 3
    }
    SECTION("an error") {
        c.type("/0=");
        c.press(IDC_BUTTON_CONVERT);
        CHECK(c.lcd() == "Ошибка");
        c.choose("English");
        CHECK(c.lcd() == "Error");
        c.choose("Русский");
        c.pick(IDC_COMBO_CATEGORY, "Расход топлива (двигатели)");
        c.pick(IDC_COMBO_FROM, "литров/100 километров");
        c.pick(IDC_COMBO_TO, "километр/литр");
        c.key(CORE_KEY_ESCAPE);
        c.press(IDC_BUTTON_CONVERT);                        // 100 / 0
        CHECK(c.lcd() == "Ошибка");
        c.choose("English");
        CHECK(c.lcd() == "Error");
        c.key(CORE_KEY_ESCAPE);
        c.type("5");
        c.press(IDC_BUTTON_CONVERT);
        CHECK(c.lcd() == "20,");
        c.choose("Русский");
    }
    SECTION("another language keeps the units") {
        c.choose("English");
        CHECK(c.picked(IDC_COMBO_CATEGORY) == "Lengths");
        CHECK(c.lcd() == "2,");
        c.press(IDC_BUTTON_CONVERT);
        CHECK(c.lcd() == "3,218688");
    }
    SECTION("another mode does not") {
        c.choose("Обычный");
        c.choose("Перевод");
        CHECK(c.window.state.at(IDC_COMBO_CATEGORY).current == 0);
    }
    const std::vector<std::string> list = c.window.state.at(IDC_COMBO_CATEGORY).list;
    CHECK(std::is_sorted(list.begin(), list.end()));
    CHECK(list.size() == 12);
    for (const char *currency : { "Валюта", "Currencies" }) CHECK(std::find(list.begin(), list.end(), currency) == list.end());
    for (size_t i = list.size(); i-- > 0; ) {               // every unit of every category has a name
        c.window.events->choose(IDC_COMBO_CATEGORY, int(i));
        CHECK(c.window.state.at(IDC_COMBO_CATEGORY).current == int(i));
        const std::vector<std::string> units = c.window.state.at(IDC_COMBO_FROM).list;
        CHECK(units.size() >= 4);
        CHECK(std::find(units.begin(), units.end(), "") == units.end());
    }
}

TEST_CASE("statistics")
{
    Calculator c(LAYOUT_SCIENTIFIC);
    FakeWindow &w = c.window;
    CHECK_FALSE(c.enabled(IDC_BUTTON_AVE));
    c.press(IDC_BUTTON_STA);
    REQUIRE(w.statisticsOpen);
    for (const char *n : { "1", "2", "6" }) { c.type(n); c.press(IDC_BUTTON_DAT); }
    CHECK(w.state.at(IDC_LIST_STAT).list == std::vector<std::string>{ "1", "2", "6" });
    CHECK(w.state.at(IDC_TEXT_NITEMS).text == "n=3");
    c.press(IDC_BUTTON_AVE);
    CHECK(c.lcd() == "3,");

    SECTION("its buttons") {
        w.row = 1;
        w.events->command(IDC_BUTTON_LOAD);  CHECK(c.lcd() == "2,");
        w.events->command(IDC_BUTTON_CD);    CHECK(w.state.at(IDC_LIST_STAT).list == std::vector<std::string>{ "1", "6" });
        w.row = -1;
        w.events->command(IDC_BUTTON_CD);    CHECK(w.state.at(IDC_LIST_STAT).list.size() == 2);     // no line is selected
        const std::string number = c.lcd();
        w.events->command(IDC_BUTTON_LOAD);  CHECK(c.lcd() == number);
        w.row = 0;
        w.events->command(IDC_BUTTON_LOAD);  CHECK(c.lcd() == "1,");
        w.events->command(IDC_BUTTON_CD);    CHECK(w.state.at(IDC_LIST_STAT).list == std::vector<std::string>{ "6" });
        w.events->command(IDC_BUTTON_CAD);   CHECK(w.state.at(IDC_LIST_STAT).list.empty());
        w.active = Form::Statistics;
        const int focused = w.focused;
        w.events->command(IDC_BUTTON_RET);   CHECK((w.active == Form::Main && w.focused == focused + 1));
        c.press(IDC_BUTTON_STA);             CHECK(w.active == Form::Statistics);
        CHECK(w.statisticsBuilds == 1);                     // it was already open
    }
    SECTION("another language keeps the numbers") {
        c.choose("English");
        CHECK(w.statisticsOpen);
        CHECK(w.statistics.title == "Statistics box");
        CHECK(w.state.at(IDC_LIST_STAT).list.size() == 3);
        c.press(IDC_BUTTON_AVE);
        CHECK(c.lcd() == "3,");
    }
    SECTION("the user closes the window") {
        w.statisticsOpen = false;
        w.events->closed(Form::Statistics);
        CHECK_FALSE(c.enabled(IDC_BUTTON_AVE));
        CHECK(calc_stat_count() == 0);
        c.press(IDC_BUTTON_STA);                            // and opens it again
        CHECK((w.statisticsOpen && w.state.at(IDC_LIST_STAT).list.empty()));
    }
    SECTION("another mode closes it") {
        c.choose("Обычный");
        CHECK_FALSE(w.statisticsOpen);
        CHECK(calc_stat_count() == 0);
        c.choose("Инженерный");
        CHECK_FALSE(w.statisticsOpen);
        CHECK_FALSE(c.enabled(IDC_BUTTON_AVE));
        c.press(IDC_BUTTON_STA);
        CHECK((w.statisticsOpen && c.enabled(IDC_BUTTON_AVE)));
    }
    SECTION("in the middle of a calculation") {
        for (int i = 0; i < 2; i++) {                       // open it, then only bring it to the front
            c.key(CORE_KEY_ESCAPE);
            c.type("5+");
            c.press(IDC_BUTTON_STA);
            c.type("-3=");
            CHECK(c.lcd() == "2,");                         // the operator is replaced, as without it
        }
    }
}

TEST_CASE("themes")
{
    Calculator c;
    c.type("42");
    for (int t = themeCount - 1; t >= 0; t--) {
        const std::string &key = someThemes[size_t(t)].key;
        c.choose(key == "ocean" ? "Ocean" : language(true)("theme." + key));
        CHECK(c.window.theme == key);
        CHECK(c.settings.saved["theme"] == key);
        for (int i = 0; i < themeCount; i++) CHECK(c.checked(IDM_THEME_FIRST + i) == (i == t));
        CHECK(c.lcd() == "42,");
    }
}

TEST_CASE("scale of a window that can change it at once")
{
    Calculator c;
    c.window.scale = 100;
    c.window.answer = true;
    c.type("42");
    for (const char *scale : { "150%", "200%", "100%" }) {
        c.choose(scale);
        CHECK(std::to_string(c.window.scale) + "%" == scale);
        CHECK(c.settings.saved["scale"] + "%" == scale);
        for (int i = 0; i < scaleCount; i++) CHECK(c.checked(IDM_SCALE_FIRST + i) == (scales[i] == c.window.scale));
    }
    CHECK(c.window.question.empty());
    CHECK(c.window.restarts == 0);
    CHECK(c.lcd() == "42,");
}

TEST_CASE("scale")
{
    Calculator c;
    FakeWindow &w = c.window;
    c.type("42");
    CHECK(c.checked(IDM_SCALE_FIRST));

    c.choose("150%");                                       // the user answers "later"
    CHECK(w.question.find("после перезапуска") != std::string::npos);
    CHECK(w.question.find("память, журнал и статистика не сохранятся") != std::string::npos);
    CHECK(w.question.find("|Перезапустить сейчас|Позже") != std::string::npos);
    CHECK(w.restarts == 0);
    CHECK(c.settings.saved["scale"] == "150");
    for (int i = 0; i < scaleCount; i++) CHECK(c.checked(IDM_SCALE_FIRST + i) == (scales[i] == 150));
    CHECK(c.lcd() == "42,");

    w.question = "";
    c.choose("100%");                                       // the window already has this scale
    CHECK(w.question.empty());
    CHECK(c.settings.saved["scale"] == "100");

    c.choose("Инженерный");
    c.choose("English");
    w.answer = true;
    c.choose("200%");                                       // "now"
    CHECK(w.question.find("the memory, the history and the statistics will not be kept.|Restart now|Later") != std::string::npos);
    CHECK(w.restarts == 1);
    CHECK(c.settings.saved["scale"] == "200");
    CHECK(c.settings.saved["layout"] == std::to_string(LAYOUT_SCIENTIFIC));   // saved as when the window is closed

    Calculator again(LAYOUT_STANDARD, { { "scale", "200" } });
    CHECK(again.checked(IDM_SCALE_FIRST + 3));
    again.choose("200%");
    CHECK(again.window.question.empty());
    Calculator damaged(LAYOUT_STANDARD, { { "scale", "5000" } });
    CHECK(damaged.checked(IDM_SCALE_FIRST));
}

TEST_CASE("history panel")
{
    Calculator c;
    const int width = c.window.main.width;
    auto lines = [&c] { return c.window.state.at(IDC_LIST_HISTORY).list; };
    auto open = [&c] { return c.window.state.count(IDC_LIST_HISTORY) == 1; };
    auto ctrlH = [&c](bool repeat = false) { KeyPress k; k.ch = 'H'; k.ctrl = true; k.repeat = repeat; return c.window.events->key(k); };
    CHECK(!open());                                         // closed by default
    CHECK(!c.checked(IDM_HISTORY));
    c.type("2+3=");                                         // recorded even while the panel is closed
    c.type("7*");
    c.choose("Журнал");
    CHECK(open());
    CHECK(c.checked(IDM_HISTORY));
    CHECK(c.window.main.width > width);
    CHECK(c.settings.saved["history"] == "true");
    CHECK(c.lcd() == "7,");                                 // the calculation goes on
    c.type("6=");
    CHECK(c.lcd() == "42,");
    CHECK(lines() == std::vector<std::string> { "7 * 6 =\n42", "2 + 3 =\n5" });

    c.window.events->choose(IDC_LIST_HISTORY, 1);           // a double click
    CHECK(c.lcd() == "5,");
    c.type("+1=");
    CHECK(c.lcd() == "6,");
    CHECK(lines().front() == "5 + 1 =\n6");

    CHECK(ctrlH());
    CHECK(!open());
    CHECK(c.window.main.width == width);
    CHECK(c.settings.saved["history"] == "false");
    CHECK(ctrlH());
    CHECK(ctrlH(true));                                     // holding the keys does not make it blink
    CHECK(open());
    CHECK(lines().size() == 3);

    c.choose("Инженерный");                                 // other modes and languages keep it
    CHECK(lines().size() == 3);
    c.choose("English");
    CHECK(lines().size() == 3);
    CHECK(c.inMenu("History"));
    c.choose("Hex");
    c.type("ff+1=");
    CHECK(lines().front() == "Hex: FF + 1 =\n100");
    c.choose("Octal");
    c.type("7+1=");
    CHECK(lines().front() == "Oct: 7 + 1 =\n10");
    c.choose("Binary");
    c.type("1+1=");
    CHECK(lines().front() == "Bin: 1 + 1 =\n10");
    c.choose("Hex");
    CHECK(lines().at(2) == "Hex: FF + 1 =\n100");

    c.press(IDC_BUTTON_CLEAR_HISTORY);
    CHECK(lines().empty());
    CHECK(!c.enabled(IDC_BUTTON_CLEAR_HISTORY));            // nothing to clear
    CHECK(c.lcd() == "2");
    c.type("+1=");
    CHECK((lines().size() == 1 && c.enabled(IDC_BUTTON_CLEAR_HISTORY)));

    Calculator again(LAYOUT_STANDARD, { { "history", "true" } });
    CHECK(again.window.state.count(IDC_LIST_HISTORY) == 1); // open as it was left, but empty
    CHECK(again.window.state.at(IDC_LIST_HISTORY).list.empty());
}

TEST_CASE("expression line")
{
    Calculator c(LAYOUT_SCIENTIFIC);
    const Page plain = c.window.main;
    auto line = [&c] { return c.window.state.at(IDC_TEXT_OUTPUT).expression; };
    auto open = [&c] {
        for (const Control &control : c.window.main.controls)
            if (control.expression) { CHECK(control.id == IDC_TEXT_OUTPUT); return true; }
        return false;
    };
    auto ctrlE = [&c](bool repeat = false) { KeyPress k; k.ch = 'E'; k.ctrl = true; k.repeat = repeat; return c.window.events->key(k); };
    CHECK(!open());                                         // the classic look by default
    CHECK(!c.checked(IDM_EXPRESSION));
    c.type("((2,5+3");
    CHECK(line() == "");
    c.choose("Строка выражения");
    CHECK(open());
    CHECK(c.checked(IDM_EXPRESSION));
    CHECK(c.settings.saved["expression"] == "true");
    CHECK(c.window.main.width == plain.width);
    CHECK(c.window.main.height > plain.height);
    CHECK(c.lcd() == "3,");                                 // the calculation goes on
    CHECK(line() == "((2,5 + 3");                           // what was typed before is there, too
    c.type(")+4)*2");
    CHECK(line() == "((2,5 + 3) + 4) * 2");
    CHECK(c.lcd() == "2,");
    c.type("=");
    CHECK(line() == "((2,5 + 3) + 4) * 2 =");
    CHECK(c.lcd() == "19,");

    CHECK(ctrlE());
    CHECK(!open());
    CHECK(line() == "");
    CHECK(c.settings.saved["expression"] == "false");
    CHECK(c.window.main.height == plain.height);
    CHECK(ctrlE());
    CHECK(ctrlE(true));                                     // holding the keys does not make it blink
    CHECK(open());
    CHECK(line() == "((2,5 + 3) + 4) * 2 =");

    c.choose("Журнал");                                     // together with the history: the same text
    CHECK(open());
    CHECK(c.window.state.at(IDC_LIST_HISTORY).list.front() == line() + "\n19");
    c.window.events->choose(IDC_LIST_HISTORY, 0);
    CHECK(line() == "19");
    c.choose("Журнал");
    CHECK(open());

    c.type("1/0=");                                         // an error in the language of the window
    CHECK(c.lcd() == "Ошибка");
    CHECK(line() == "1 / 0 =");
    c.choose("English");
    CHECK(open());
    CHECK(c.lcd() == "Error");
    CHECK(line() == "1 / 0 =");
    CHECK(c.inMenu("Expression line"));
    c.key(CORE_KEY_ESCAPE);
    CHECK(line() == "");

    c.press(IDC_BUTTON_STA);                                // statistics
    c.type("7");
    c.press(IDC_BUTTON_DAT);
    c.type("2+");
    c.window.row = 0;
    c.window.events->command(IDC_BUTTON_LOAD);
    CHECK(line() == "2 + 7");

    c.choose("Standard");                                   // the other modes
    CHECK(open());
    CHECK(line() == "2 + 0");
    c.key(CORE_KEY_ESCAPE);
    c.choose("Conversion");
    CHECK(open());
    c.pick(IDC_COMBO_CATEGORY, "Lengths");
    c.pick(IDC_COMBO_FROM, "Miles");
    c.pick(IDC_COMBO_TO, "Kilometers");
    c.type("2");
    c.press(IDC_BUTTON_CONVERT);
    CHECK(line() == "3,218688");
    CHECK(c.lcd() == "3,218688");

    Calculator again(LAYOUT_STANDARD, { { "expression", "true" } });
    CHECK(again.checked(IDM_EXPRESSION));                   // as it was left
    again.type("1+2");
    CHECK(again.window.state.at(IDC_TEXT_OUTPUT).expression == "1 + 2");
    Calculator off(LAYOUT_STANDARD, { { "expression", "false" } });
    CHECK(!off.checked(IDM_EXPRESSION));
}

TEST_CASE("bits of the number")
{
    Calculator c(LAYOUT_SCIENTIFIC);
    const Page plain = c.window.main;
    auto open = [&c] { return c.window.state.count(IDC_BIT_FIRST) == 1; };
    auto bit = [&c](int n) { c.press(IDC_BIT_FIRST + n); };
    auto line = [&c] { return c.window.state.at(IDC_TEXT_OUTPUT).expression; };
    auto ctrlB = [&c](bool repeat = false) { KeyPress k; k.ch = 'B'; k.ctrl = true; k.repeat = repeat; return c.window.events->key(k); };
    // "1B6B/64": the cells with 1 on them as a number in Hex, and how many can be pressed
    auto bits = [&c] {
        unsigned long long value = 0;
        int count = 0;
        for (int n = 0; n < 64; n++) count += c.enabled(IDC_BIT_FIRST + n);
        for (int n = 0; n < 64; n++) {
            const ItemState &s = c.window.state.at(IDC_BIT_FIRST + n);
            CHECK(s.visible);
            CHECK(s.enabled == (n < count));                // the lowest ones
            CHECK(s.text == (s.checked ? "1" : "0"));
            if (s.checked) value |= 1ULL << n;
        }
        char text[40];
        snprintf(text, sizeof(text), "%llX/%d", value, count);
        return std::string(text);
    };
    CHECK(!open());                                         // the classic look by default
    CHECK(!c.checked(IDM_BITS));
    c.type("89,99*78=");
    c.choose("Биты числа");
    CHECK(open());
    CHECK(c.checked(IDM_BITS));
    CHECK(c.settings.saved["bits"] == "true");
    CHECK(c.window.main.width == plain.width);
    CHECK(c.window.main.height > plain.height);
    CHECK(c.lcd() == "7019,22");                            // the calculation goes on
    CHECK(bits() == "1B6B/64");
    bit(0);
    CHECK(c.lcd() == "7018,");                              // without the fraction
    CHECK(bits() == "1B6A/64");
    c.choose("Копировать");
    CHECK(c.clipboard.contents == "7018");
    c.type("+1=");
    CHECK(c.lcd() == "7019,");
    CHECK(bits() == "1B6B/64");
    c.type("12");                                           // follows every key
    CHECK(bits() == "C/64");
    c.key(CORE_KEY_BACK);
    CHECK(bits() == "1/64");
    CHECK(c.window.flashed.back() != IDC_BIT_FIRST);

    CHECK(ctrlB());
    CHECK(!open());
    CHECK(c.settings.saved["bits"] == "false");
    CHECK(c.window.main.height == plain.height);
    CHECK(c.window.main.controls.size() == plain.controls.size());
    CHECK(ctrlB());
    CHECK(ctrlB(true));                                     // holding the keys does not make it blink
    CHECK(open());
    CHECK(c.lcd() == "1,");

    // the number of bits
    c.press(IDC_RADIO_HEX);
    c.type("FF");
    CHECK(bits() == "FF/64");
    c.press(IDC_RADIO_BYTE);
    CHECK(bits() == "FF/8");
    bit(7);
    CHECK(c.lcd() == "7F");
    c.window.events->command(IDC_BIT_FIRST + 8);            // a cell that is not enabled
    CHECK(c.lcd() == "7F");
    CHECK(bits() == "7F/8");
    c.press(IDC_RADIO_WORD);
    CHECK(bits() == "7F/16");
    c.press(IDC_RADIO_DWORD);
    CHECK(bits() == "7F/32");
    c.press(IDC_RADIO_DEC);
    CHECK(bits() == "7F/64");

    // too large, and an error
    c.type("*1");
    c.press(IDC_BUTTON_EXP);
    c.type("30=");
    CHECK(bits() == "0/0");
    c.key(CORE_KEY_ESCAPE);
    c.type("1/0=");
    CHECK(c.lcd() == "Ошибка");
    CHECK(bits() == "0/0");
    c.window.events->command(IDC_BIT_FIRST);
    CHECK(c.lcd() == "Ошибка");
    c.key(CORE_KEY_ESCAPE);
    CHECK(bits() == "0/64");

    // together with the expression line, the history, a constant, the memory and the statistics
    c.choose("Строка выражения");
    c.choose("Журнал");
    CHECK(open());
    c.type("5+");
    bit(1);
    CHECK(line() == "5 + 7");
    c.type("=");
    CHECK(c.lcd() == "12,");
    CHECK(c.window.state.at(IDC_LIST_HISTORY).list.front() == "5 + 7 =\n12");
    c.window.events->choose(IDC_LIST_HISTORY, 1);
    CHECK(c.lcd() == "1,27e+32");
    CHECK(bits() == "0/0");
    c.window.events->choose(IDC_LIST_HISTORY, 2);
    CHECK(c.lcd() == "7019,");
    CHECK(bits() == "1B6B/64");
    c.choose("Скорость света");
    CHECK(line() == "c");
    bit(0);
    CHECK(line() == "299792459");
    c.press(IDC_BUTTON_MS);
    c.key(CORE_KEY_ESCAPE);
    c.press(IDC_BUTTON_MR);
    CHECK(c.lcd() == "299792459,");
    c.press(IDC_BUTTON_STA);
    c.type("1");
    bit(1);
    c.press(IDC_BUTTON_DAT);
    CHECK(c.window.state.at(IDC_LIST_STAT).list == std::vector<std::string> { "3" });

    // the tool tips, in both languages
    auto tips = [&c](const std::string &word) {
        int found = 0;
        for (const Control &control : c.window.main.controls) {
            if (control.kind != Kind::Bit) continue;
            const int n = control.id - IDC_BIT_FIRST;
            CHECK(control.text == word + " " + std::to_string(n) + " = " + std::to_string(1ULL << n));
            found++;
        }
        return found;
    };
    CHECK(tips("Бит") == 64);
    c.choose("English");
    CHECK(open());
    CHECK(tips("Bit") == 64);
    CHECK(c.inMenu("Bits of the number"));

    // the other modes
    c.choose("Standard");
    CHECK(open());
    c.key(CORE_KEY_ESCAPE);
    bit(3);
    CHECK(c.lcd() == "8,");
    c.choose("Conversion");
    CHECK(open());
    CHECK(bits() == "0/64");                                // another mode begins with 0
    c.pick(IDC_COMBO_CATEGORY, "Lengths");
    c.pick(IDC_COMBO_FROM, "Miles");
    c.pick(IDC_COMBO_TO, "Kilometers");
    c.type("2");
    bit(0);
    c.press(IDC_BUTTON_CONVERT);
    CHECK(c.lcd() == "4,828032");
    CHECK(bits() == "4/64");

    Calculator again(LAYOUT_STANDARD, { { "bits", "true" } });
    CHECK(again.checked(IDM_BITS));                         // as it was left
    CHECK(again.window.state.count(IDC_BIT_FIRST + 63) == 1);
    Calculator off(LAYOUT_STANDARD, { { "bits", "false" } });
    CHECK(!off.checked(IDM_BITS));
    CHECK(off.window.state.count(IDC_BIT_FIRST) == 0);
}

TEST_CASE("languages")
{
    Calculator c(LAYOUT_SCIENTIFIC);
    c.type("2+40");
    c.choose("English");
    CHECK(c.window.menu.at(1).text == "&View");
    CHECK(c.settings.saved["language"] == "en");
    CHECK(c.lcd() == "40,");                                // the number format is a system setting
    c.type("=");
    CHECK(c.lcd() == "42,");                                // the pending operation is not lost
    c.type("0r");
    CHECK(c.lcd() == "Error");
    const int focused = c.window.focused;
    c.choose("Русский");
    CHECK(c.window.focused > focused);
    CHECK(c.window.menu.at(1).text == "В&ид");
    CHECK(c.settings.saved["language"] == "ru");
    CHECK(c.lcd() == "Ошибка");
    c.choose("English");
    c.choose("Same as system");
    CHECK(c.settings.saved["language"] == "system");
    CHECK(c.window.menu.at(1).text == "В&ид");
}

TEST_CASE("settings are saved when the window is closed")
{
    std::map<std::string, std::string> saved;
    {
        Calculator c;
        c.choose("Инженерный");
        c.choose("Группировать");
        CHECK(c.settings.saved["layout"] == "1");
        c.window.events->closed(Form::Main);
        saved = c.settings.saved;
    }
    Calculator again(LAYOUT_STANDARD, saved);
    CHECK(core_layout() == LAYOUT_SCIENTIFIC);
    CHECK(again.checked(IDM_VIEW_GROUP));
}

TEST_CASE("everything that was chosen is chosen again at the next start")
{
    std::vector<int> items = { IDM_VIEW_STANDARD, IDM_VIEW_SCIENTIFIC, IDM_VIEW_CONVERSION, IDM_VIEW_GROUP, IDM_HISTORY, IDM_EXPRESSION, IDM_BITS };
    for (int i = 0; i < themeCount; i++) items.push_back(IDM_THEME_FIRST + i);
    for (int i = 0; i <= languageCount; i++) items.push_back(IDM_LANGUAGE_FIRST + i);
    for (int i = 0; i < scaleCount; i++) items.push_back(IDM_SCALE_FIRST + i);
    std::map<std::string, std::string> saved;
    for (int round = 0; round < 2; round++) for (int id : items) {      // the second round switches the groups and the panels off
        std::set<int> chosen;
        {
            Calculator c(LAYOUT_STANDARD, saved);
            c.window.events->command(id);
            chosen = c.chosen();
            CHECK(bool(chosen.count(id)) == (round == 0 || (id != IDM_VIEW_GROUP && id != IDM_HISTORY && id != IDM_EXPRESSION && id != IDM_BITS)));
            c.window.events->closed(Form::Main);
            saved = c.settings.saved;
        }
        INFO("menu item " << id);
        CHECK(Calculator(LAYOUT_STANDARD, saved).chosen() == chosen);
    }
}

// nothing overlaps and nothing sticks out of the window
TEST_CASE("layout")
{
    auto bottomOf = [](const Page &page) {                  // of the lowest button
        int bottom = 0;
        for (const Control &c : page.controls) if (c.kind == Kind::Button) bottom = std::max(bottom, c.rect.y + c.rect.h);
        return bottom;
    };
    for (int layout = 0; layout <= LAYOUT_RPN; layout++) for (bool russian : { false, true }) for (bool hex : { false, true }) {
        if (hex && layout != LAYOUT_SCIENTIFIC && layout != LAYOUT_RPN) continue;
        core_reset();
        core_set_layout(layout);
        if (hex) core_press(IDC_RADIO_HEX);
        const Page plain = mainPage(layout, language(russian), false, false, false);
        for (bool expression : { false, true }) for (bool bits : { false, true }) {
            INFO("mode " << layout << ", expression " << expression << ", bits " << bits);
            const Page main = mainPage(layout, language(russian), false, expression, bits);
            Page wide = mainPage(layout, language(russian), true, expression, bits);
            // the expression line makes the display higher, the bits are below it; both move the rest down
            const bool typed = expression && layout != LAYOUT_RPN;          // there the stack takes its place
            const int line = typed ? 16 : 0, panel = main.height - plain.height - line;
            CHECK((panel > 0) == bits);
            CHECK(main.width == plain.width);
            REQUIRE(main.controls.size() == plain.controls.size() + (bits ? 64 + 8 : 0));
            for (size_t i = 0; i < plain.controls.size(); i++) {
                const Control &a = plain.controls[i], &b = main.controls[i];
                const bool display = a.kind == Kind::Display;
                CHECK((a.id == b.id && a.rect.x == b.rect.x && a.rect.w == b.rect.w));
                CHECK(b.rect.y == a.rect.y + (display ? 0 : line + panel));
                CHECK(b.rect.h == a.rect.h + (display ? line : 0));
                CHECK(b.expression == (display && typed));
                CHECK(b.stack == (display && layout == LAYOUT_RPN));
            }
            const int bottom = bottomOf(main);
            // the bits are between the display and everything else
            int above = 0, below = main.height;
            for (size_t i = 0; i < plain.controls.size(); i++) {
                const Rect &a = main.controls[i].rect;
                if (main.controls[i].kind == Kind::Display) above = a.y + a.h;
                else                                        below = std::min(below, a.y);
            }
            if (bits) {
                std::map<int, Rect> cell, number;
                for (size_t i = plain.controls.size(); i < main.controls.size(); i++) {
                    const Control &c = main.controls[i];
                    if (c.kind == Kind::Bit) cell[c.id - IDC_BIT_FIRST] = c.rect;
                    else { CHECK((c.kind == Kind::Label && c.id == IDC_STATIC)); number[std::atoi(c.text.c_str())] = c.rect; }
                }
                REQUIRE(cell.size() == 64);
                REQUIRE((cell.begin()->first == 0 && cell.rbegin()->first == 63));
                REQUIRE(number.size() == 8);
                const int inRow = layout == LAYOUT_STANDARD ? 16 : 32;
                for (int n = 0; n < 64; n++) {
                    INFO("bit " << n);
                    const Rect &a = cell[n];
                    CHECK((a.w == cell[0].w && a.h == cell[0].h && a.w >= 12 && a.h >= 14));
                    CHECK(a.x >= 8);
                    CHECK(a.y - above >= 5);
                    CHECK(below - (a.y + a.h) >= 5);
                    if (n + inRow < 64) {                   // the higher ones are above
                        CHECK(a.x == cell[n + inRow].x);
                        CHECK(a.y >= cell[n + inRow].y + a.h);
                    }
                    if (n % inRow == 0) continue;           // from right to left, a space after four and more after eight
                    const Rect &right = cell[n - 1];
                    const int space = right.x - (a.x + a.w);
                    CHECK(a.y == right.y);
                    if (n % 8 == 0)      CHECK(space >= 14);
                    else if (n % 4 == 0) CHECK((space > 0 && space < 8));
                    else                 CHECK(space == 0);
                }
                for (int n = 0; n < 64; n += 8) {           // the number of the lowest bit is to the right of every byte
                    INFO("number " << n);
                    REQUIRE(number.count(n));
                    const Rect &a = number[n];
                    CHECK((a.y == cell[n].y && a.h == cell[n].h));
                    CHECK(a.x > cell[n].x + cell[n].w);
                    CHECK(a.w >= 13);
                    CHECK(a.x + a.w <= (n % inRow ? cell[n - 1].x : main.width - 4));
                }
            }
            // the history does not move anything
            CHECK(wide.height == main.height);
            CHECK(wide.width > main.width);
            REQUIRE(wide.controls.size() == main.controls.size() + 2);
            for (size_t i = 0; i < main.controls.size(); i++) {
                const Rect &a = main.controls[i].rect, &b = wide.controls[i].rect;
                CHECK((a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h));
            }
            // the list is as high as everything to the left of it; the broom belongs to the menu bar, its place is in the list
            const Control &list = wide.controls[main.controls.size()], broom = wide.controls.back();
            REQUIRE(list.kind == Kind::History);
            REQUIRE(broom.kind == Kind::Broom);
            CHECK(broom.text == (russian ? "Очистить журнал" : "Clear history"));
            CHECK(list.rect.y + list.rect.h == bottom);
            // as near as two buttons, in every mode; the margins of the window are equal
            int right = 0, left = main.width;
            for (const Control &c : main.controls) {
                if (c.kind != Kind::Button && c.kind != Kind::Display) continue;
                right = std::max(right, c.rect.x + c.rect.w);
                left = std::min(left, c.rect.x);
            }
            CHECK(list.rect.x == right + 4);
            CHECK(list.rect.w == 288);
            CHECK(wide.width == list.rect.x + list.rect.w + left);
            CHECK(broom.rect.x > list.rect.x);
            CHECK(broom.rect.x + broom.rect.w < list.rect.x + list.rect.w);
            CHECK(broom.rect.y > list.rect.y);
            CHECK(broom.rect.y + broom.rect.h < bottom);
            wide.controls.pop_back();
            for (const Page &page : { main, wide, statisticsPage(language(russian)) }) {
                std::vector<Control> shown;
                for (const Control &c : page.controls) {
                    if (c.id == IDC_STATIC || (c.id < IDM_HISTORY && !core_visible(c.id))) continue;
                    const Rect &a = c.rect;
                    INFO("mode " << layout << ", control " << c.id);
                    CHECK((a.x >= 0 && a.y >= 0 && a.x + a.w <= page.width && a.y + a.h <= page.height));
                    for (const Control &other : shown) {
                        const Rect &b = other.rect;
                        INFO("and " << other.id);
                        CHECK((a.x >= b.x + b.w || b.x >= a.x + a.w || a.y >= b.y + b.h || b.y >= a.y + a.h));
                    }
                    shown.push_back(c);
                }
                CHECK(shown.size() >= 6);
            }
        }
    }
}

// As in Windows XP: 1/x is blue in the standard mode and purple in the scientific one
// The dialogs of the original, 10% larger: nothing may move by accident
TEST_CASE("places of the controls")
{
    using Place = std::vector<int>;                         // left, top, width, height
    auto place = [](const Page &page, int id) {
        for (const Control &c : page.controls) if (c.id == id) return Place { c.rect.x, c.rect.y, c.rect.w, c.rect.h };
        return Place {};
    };
    auto frames = [](const Page &page) {
        std::vector<Place> all;
        for (const Control &c : page.controls) if (c.kind == Kind::Frame) all.push_back({ c.rect.x, c.rect.y, c.rect.w, c.rect.h });
        return all;
    };
    core_reset();
    for (bool russian : { false, true }) {
        const Page scientific = mainPage(LAYOUT_SCIENTIFIC, language(russian), false, false, false);
        CHECK((scientific.width == 521 && scientific.height == 306));
        const int columns[] = { 8, 63, 106, 149, 203, 257, 300, 343, 386, 429, 472 }, rows[] = { 122, 158, 194, 230, 265 };
        for (int n = 0; n < 55; n++) {
            INFO("button " << n);
            CHECK(place(scientific, IDC_BUTTON_STA + n) == Place { columns[n / 5], rows[n % 5], 40, 32 });
        }
        const std::map<int, Place> others = {
            { IDC_TEXT_OUTPUT, { 8, 2, 503, 40 } }, { IDC_TEXT_PARENT, { 153, 83, 30, 29 } }, { IDC_TEXT_MEMORY, { 208, 83, 30, 29 } },
            { IDC_BUTTON_BACK, { 292, 83, 71, 32 } }, { IDC_BUTTON_CE, { 366, 83, 71, 32 } }, { IDC_BUTTON_CANC, { 441, 83, 71, 32 } },
            { IDC_RADIO_HEX, { 18, 52, 55, 19 } }, { IDC_RADIO_DEC, { 73, 52, 54, 19 } }, { IDC_RADIO_OCT, { 127, 52, 55, 19 } }, { IDC_RADIO_BIN, { 182, 52, 57, 19 } },
            { IDC_CHECK_INV, { 18, 88, 68, 19 } }, { IDC_CHECK_HYP, { 86, 88, 59, 19 } },
            { IDC_RADIO_DEG, { 253, 52, 89, 19 } }, { IDC_RADIO_RAD, { 342, 52, 89, 19 } }, { IDC_RADIO_GRAD, { 431, 52, 79, 19 } },
            { IDC_RADIO_QWORD, { 253, 52, 64, 19 } }, { IDC_RADIO_DWORD, { 317, 52, 64, 19 } }, { IDC_RADIO_WORD, { 381, 52, 65, 19 } }, { IDC_RADIO_BYTE, { 446, 52, 64, 19 } } };
        for (const auto &o : others) { INFO("control " << o.first); CHECK(place(scientific, o.first) == o.second); }
        CHECK(frames(scientific) == std::vector<Place> { { 8, 47, 233, 29 }, { 8, 83, 139, 29 }, { 243, 47, 269, 29 } });
        for (const Control &c : scientific.controls) {      // in the middle of the frame, not at its left side
            if (c.kind != Kind::Radio && c.kind != Kind::Check) continue;
            INFO("control " << c.id);
            int found = 0;
            for (const Place &f : frames(scientific)) {
                if (c.rect.x < f[0] || c.rect.x >= f[0] + f[2] || c.rect.y < f[1] || c.rect.y >= f[1] + f[3]) continue;
                CHECK(2 * c.rect.y + c.rect.h == 2 * f[1] + f[3]);
                CHECK(c.rect.x - f[0] >= 10);
                CHECK(c.rect.x + c.rect.w < f[0] + f[2]);
                found++;
            }
            CHECK(found == 1);
        }

        const struct { int layout, width, height; int x[6], y[4]; std::map<int, Place> others; } small[] = {
            { LAYOUT_STANDARD, 279, 244, { 8, 59, 102, 145, 188, 231 }, { 95, 131, 167, 203 }, {
                { IDC_TEXT_OUTPUT, { 8, 2, 262, 40 } }, { IDC_TEXT_MEMORY, { 13, 58, 30, 29 } }, { IDC_BUTTON_BACK, { 59, 56, 69, 32 } },
                { IDC_BUTTON_CE, { 132, 56, 68, 32 } }, { IDC_BUTTON_CANC, { 203, 56, 68, 32 } } } },
            { LAYOUT_CONVERSION, 528, 247, { 251, 310, 353, 396, 439, 482 }, { 101, 135, 169, 203 }, {
                { IDC_TEXT_OUTPUT, { 8, 2, 515, 40 } }, { IDC_TEXT_MEMORY, { 251, 58, 40, 32 } }, { IDC_BUTTON_BACK, { 310, 58, 66, 30 } },
                { IDC_BUTTON_CE, { 383, 58, 66, 30 } }, { IDC_BUTTON_CANC, { 455, 58, 66, 30 } }, { IDC_BUTTON_CONVERT, { 58, 203, 125, 30 } },
                { IDC_COMBO_CATEGORY, { 8, 70, 231, 23 } }, { IDC_COMBO_FROM, { 8, 122, 231, 23 } }, { IDC_COMBO_TO, { 8, 171, 231, 23 } } } } };
        const int buttons[4][6] = { { IDC_BUTTON_MC, IDC_BUTTON_7, IDC_BUTTON_8, IDC_BUTTON_9, IDC_BUTTON_DIV, IDC_BUTTON_SQRT },
                                    { IDC_BUTTON_MR, IDC_BUTTON_4, IDC_BUTTON_5, IDC_BUTTON_6, IDC_BUTTON_MULT, IDC_BUTTON_PERCENT },
                                    { IDC_BUTTON_MS, IDC_BUTTON_1, IDC_BUTTON_2, IDC_BUTTON_3, IDC_BUTTON_SUB, IDC_BUTTON_RX },
                                    { IDC_BUTTON_MP, IDC_BUTTON_0, IDC_BUTTON_SIGN, IDC_BUTTON_DOT, IDC_BUTTON_ADD, IDC_BUTTON_EQU } };
        for (const auto &m : small) {
            const Page page = mainPage(m.layout, language(russian), false, false, false);
            CHECK((page.width == m.width && page.height == m.height));
            for (int y = 0; y < 4; y++) for (int x = 0; x < 6; x++) { INFO("button " << buttons[y][x]); CHECK(place(page, buttons[y][x]) == Place { m.x[x], m.y[y], 40, 32 }); }
            for (const auto &o : m.others) { INFO("control " << o.first); CHECK(place(page, o.first) == o.second); }
            CHECK(frames(page).empty());
            std::map<std::string, Place> labels, expected;  // each above its list, with room for a larger font
            for (const Control &c : page.controls) if (c.kind == Kind::Label) labels[c.text] = { c.rect.x, c.rect.y, c.rect.w, c.rect.h };
            if (m.layout == LAYOUT_CONVERSION)
                expected = { { russian ? "Категория:" : "Category:", { 8, 49, 231, 18 } }, { russian ? "Конвертировать из:" : "Convert from:", { 8, 101, 231, 18 } },
                             { russian ? "Конвертировать в:" : "Convert to:", { 8, 149, 231, 18 } } };
            CHECK(labels == expected);
        }

        // with the bits, the expression line and the history
        const struct { int layout, height; std::map<int, Place> places; } full[] = {
            { LAYOUT_SCIENTIFIC, 362, { { 63, { 8, 64, 13, 16 } }, { 60, { 47, 64, 13, 16 } }, { 59, { 63, 64, 13, 16 } }, { 32, { 483, 64, 13, 16 } }, { 0, { 483, 82, 13, 16 } },
                { IDC_LIST_HISTORY, { 516, 2, 288, 351 } }, { IDC_BUTTON_CLEAR_HISTORY, { 764, 329, 22, 22 } } } },
            { LAYOUT_STANDARD, 336, { { 63, { 8, 64, 13, 16 } }, { 48, { 241, 64, 13, 16 } }, { 15, { 8, 118, 13, 16 } }, { 0, { 241, 118, 13, 16 } },
                { IDC_LIST_HISTORY, { 275, 2, 288, 325 } }, { IDC_BUTTON_CLEAR_HISTORY, { 523, 303, 22, 22 } } } },
            { LAYOUT_CONVERSION, 303, { { 63, { 8, 64, 13, 16 } }, { 32, { 489, 64, 13, 16 } }, { 7, { 395, 82, 13, 16 } }, { 0, { 489, 82, 13, 16 } },
                { IDC_LIST_HISTORY, { 527, 2, 288, 289 } }, { IDC_BUTTON_CLEAR_HISTORY, { 775, 267, 22, 22 } } } } };
        for (const auto &m : full) {
            const Page page = mainPage(m.layout, language(russian), true, true, true);
            CHECK(page.height == m.height);
            for (const auto &o : m.places) { INFO("mode " << m.layout << ", control " << o.first); CHECK(place(page, o.first < 64 ? IDC_BIT_FIRST + o.first : o.first) == o.second); }
            int numbers = 0;                                // 56, 48, ... 0: to the right of these bits
            for (const Control &c : page.controls) {
                if (c.role != Role::BitNumber) continue;
                const Place bit = place(page, IDC_BIT_FIRST + std::atoi(c.text.c_str()));
                CHECK(Place { c.rect.x, c.rect.y, c.rect.w, c.rect.h } == Place { bit[0] + 16, bit[1], 14, 16 });
                numbers++;
            }
            CHECK(numbers == 8);
        }

        const Page statistics = statisticsPage(language(russian));
        for (const Page *page : { &scientific, &statistics }) for (const Control &c : page->controls) {
            const int id = c.id;
            const bool radio = (id >= IDC_RADIO_HEX && id <= IDC_RADIO_BIN) || (id >= IDC_RADIO_QWORD && id <= IDC_RADIO_GRAD);
            CHECK(c.kind == (id == IDC_STATIC ? Kind::Frame : radio ? Kind::Radio : id == IDC_CHECK_INV || id == IDC_CHECK_HYP ? Kind::Check
                           : id == IDC_TEXT_OUTPUT ? Kind::Display : id == IDC_TEXT_PARENT || id == IDC_TEXT_MEMORY || id == IDC_TEXT_NITEMS ? Kind::Indicator
                           : id == IDC_LIST_STAT ? Kind::List : Kind::Button));
        }
        for (const Control &c : mainPage(LAYOUT_CONVERSION, language(russian), false, false, false).controls)
            CHECK((c.kind == Kind::Combo) == (c.id == IDC_COMBO_CATEGORY || c.id == IDC_COMBO_FROM || c.id == IDC_COMBO_TO));
        CHECK((statistics.width == 269 && statistics.height == 152));
        CHECK((scientific.title == "Calc32" && statistics.title == (russian ? "Статистика" : "Statistics box")));
        CHECK(place(statistics, IDC_LIST_STAT) == Place { 7, 7, 257, 72 });
        CHECK(place(statistics, IDC_TEXT_NITEMS) == Place { 7, 122, 257, 21 });
        const int four[] = { IDC_BUTTON_RET, IDC_BUTTON_LOAD, IDC_BUTTON_CD, IDC_BUTTON_CAD };
        for (int i = 0; i < 4; i++) CHECK(place(statistics, four[i]) == Place { 7 + 66 * i, 86, 59, 29 });
    }
}

static std::multiset<std::string> words(const std::string &text)
{
    std::istringstream in(text);
    return { std::istream_iterator<std::string>(in), {} };
}

// Reverse Polish notation: what the window gets
TEST_CASE("the stack and its history")
{
    using List = std::vector<std::string>;
    Calculator c(LAYOUT_RPN, { { "history", "true" }, { "expression", "true" } });
    auto stack = [&c] { return c.window.state.at(IDC_TEXT_OUTPUT).list; };
    auto lines = [&c] { return c.window.state.at(IDC_LIST_HISTORY).list; };
    auto enter = [&c] { KeyPress k; k.key = CORE_KEY_RETURN; c.window.events->key(k); };
    CHECK(stack() == List { "T\n0", "Z\n0", "Y\n0" });
    CHECK(c.window.state.at(IDC_TEXT_OUTPUT).expression.empty());
    c.type("1,5"); enter(); c.type("2"); enter(); c.type("3");
    CHECK(stack() == List { "T\n0", "Z\n1,5", "Y\n2" });
    CHECK(c.lcd() == "3,");
    c.type("(");                                            // the keys of the buttons that were there
    CHECK(c.lcd() == "2,");
    c.type(")");
    CHECK(stack() == List { "T\n0", "Z\n0", "Y\n1,5" });
    c.type("+");
    CHECK(c.lcd() == "4,5");
    CHECK(lines() == List { "1,5 3 +\n4,5" });
    c.type("10%");
    CHECK(c.lcd() == "0,45");
    c.window.events->command(IDM_VIEW_SCIENTIFIC);
    CHECK(stack().empty());
    c.type("+1=");
    CHECK(c.lcd() == "1,45");
    CHECK(lines() == List { "0,45 + 1 =\n1,45", "1,5 3 + 10 %\n0,45" });
    c.window.events->command(IDM_VIEW_RPN);
    CHECK(c.lcd() == "1,45");
    c.window.events->choose(IDC_LIST_HISTORY, 1);
    CHECK(c.lcd() == "0,45");
    CHECK(stack() == List { "T\n0", "Z\n0", "Y\n1,45" });
    c.window.events->closed(Form::Main);
    CHECK(c.settings.saved["layout"] == "3");
}

// The window decides which themes there are
TEST_CASE("a window with one theme")
{
    FakeSettings settings;
    settings.saved = { { "theme", "dark" }, { "language", "en" } };
    FakeWindow window;
    FakeClipboard clipboard;
    window.available = { { "paper", "Paper" } };
    App app(window, clipboard, settings, { ".", ",", "en_US", "" });
    app.start();
    CHECK(window.theme == "paper");
    int found = 0;
    for (const Menu &m : window.menu) for (const Menu &sub : m.items) if (sub.text == "&Theme") { found++; CHECK((sub.items.size() == 1 && sub.items[0].text == "Paper")); }
    CHECK(found == 1);
    CHECK(window.state.at(IDM_THEME_FIRST).checked);
    app.command(IDM_THEME_FIRST + 1);                                       // there is none
    CHECK(window.theme == "paper");
    CHECK(settings.saved["theme"] == "dark");
    app.command(IDM_THEME_FIRST);
    CHECK(settings.saved["theme"] == "paper");
}

// A theme gives each of them a colour. In XP: Digit, Simple and Statistics blue, Function purple, the others red
TEST_CASE("groups of the buttons")
{
    using Groups = std::map<Role, std::multiset<std::string>>;
    const Groups simple = { { Role::Digit, words("0 1 2 3 4 5 6 7 8 9 , +/-") }, { Role::Operator, words("+ - * /") }, { Role::Equals, words("=") },
        { Role::Memory, words("MC MR MS M+") }, { Role::Clear, words("CE C Back") }, { Role::Simple, words("Sqrt % 1/x") } };
    Groups conversion = simple, scientific = simple;
    conversion[Role::Plain] = words("Convert");
    scientific[Role::Digit] = words("0 1 2 3 4 5 6 7 8 9 A B C D E F , +/-");
    scientific[Role::Operator] = words("+ - * / Mod Or And Xor Lsh Not Int");
    scientific[Role::Simple] = words("pi");
    scientific[Role::Function] = words("sin cos tan ln log 1/x dms Exp F-E x^y x^2 x^3 n! ( )");
    scientific[Role::Statistics] = words("Sta Ave Sum s Dat");
    scientific[Role::Plain] = words("Hex Dec Oct Bin Qword Dword Word Byte Degrees Radians Gradians Inv Hyp");
    Groups rpn = scientific;
    rpn[Role::Operator].insert("%");
    rpn[Role::Equals] = words("Enter");
    rpn[Role::Function] = words("sin cos tan ln log 1/x dms Exp F-E y^x x^2 x^3 n! Swap Drop");
    const std::pair<int, Groups> table[] = { { LAYOUT_STANDARD, simple }, { LAYOUT_CONVERSION, conversion }, { LAYOUT_SCIENTIFIC, scientific }, { LAYOUT_RPN, rpn } };
    for (const auto &t : table) {
        Calculator c(t.first, {}, "en");
        Groups found;
        for (const Control &control : c.window.main.controls)
            if (control.kind == Kind::Button || control.kind == Kind::Radio || control.kind == Kind::Check) found[control.role].insert(c.window.state.at(control.id).text);
        CHECK(found == t.second);
    }
}

TEST_CASE("what can be pressed with which number base")
{
    const std::string always = "MC MR MS M+ Sta +/- + - * / Mod Or And Xor Lsh Not = ( ) x^y x^2 x^3 n! 0 1 Inv Hyp Hex Dec Oct Bin CE C Back ",
        sizes = "Qword Dword Word Byte ", statistics = "Ave Sum s Dat ";
    const struct { int base; std::string others; } table[] = {
        { IDC_RADIO_DEC, "2 3 4 5 6 7 8 9 , pi Int sin cos tan ln log 1/x dms Exp F-E Degrees Radians Gradians" },
        { IDC_RADIO_HEX, "2 3 4 5 6 7 8 9 A B C D E F " + sizes }, { IDC_RADIO_OCT, "2 3 4 5 6 7 " + sizes }, { IDC_RADIO_BIN, sizes } };
    Calculator c(LAYOUT_SCIENTIFIC, {}, "en");
    for (bool open : { false, true }) {
        if (open) c.press(IDC_BUTTON_STA);
        for (const auto &t : table) {
            c.press(t.base);
            std::multiset<std::string> enabled, seen;
            for (const Control &control : c.window.main.controls) {
                if (control.kind != Kind::Button && control.kind != Kind::Radio && control.kind != Kind::Check) continue;
                if (c.enabled(control.id) && c.visible(control.id)) enabled.insert(c.window.state.at(control.id).text);
                if (control.kind == Kind::Radio && c.visible(control.id)) seen.insert(control.text);
            }
            CHECK(enabled == words(always + t.others + (open ? " " + statistics : "")));
            CHECK(seen == words("Hex Dec Oct Bin " + (t.base == IDC_RADIO_DEC ? "Degrees Radians Gradians" : sizes)));
        }
    }
}

// Whatever the user does, the window shows one consistent state, and switching its parts does not touch the calculation
TEST_CASE("a random user")
{
    static const std::vector<std::string> texts = { "", "1,5", "-7", "2+3=", "1e5", "FF", "1 234 567,8", "abc", "1/0=", "(((", "3,3e-20", "\xD0\xBF" };
    std::uint32_t seed = 7;
    auto rnd = [&seed](size_t n) { seed = seed * 1664525u + 1013904223u; return size_t((seed >> 8) % std::uint32_t(n)); };
    auto oneOf = [](const State &s, int first, int count) {
        int checked = 0;
        for (int i = 0; i < count; i++) checked += s.at(first + i).checked;
        return checked == 1;
    };
    // what a command may change in the menus; everything else must stay
    std::map<int, std::set<int>> own;
    auto may = [&own](const std::vector<int> &commands, const std::vector<int> &items) { for (int id : commands) own[id].insert(items.begin(), items.end()); };
    auto range = [](int first, int count) { std::vector<int> ids; for (int i = 0; i < count; i++) ids.push_back(first + i); return ids; };
    const std::vector<int> modes = { IDM_VIEW_STANDARD, IDM_VIEW_SCIENTIFIC, IDM_VIEW_RPN, IDM_VIEW_CONVERSION }, bases = { IDM_VIEW_HEX, IDM_VIEW_DEC, IDM_VIEW_OCT, IDM_VIEW_BIN },
        angles = { IDM_VIEW_DEG, IDM_VIEW_RAD, IDM_VIEW_GRAD }, sizes = { IDM_VIEW_QWORD, IDM_VIEW_DWORD, IDM_VIEW_WORD, IDM_VIEW_BYTE };
    for (const auto &group : { modes, bases, angles, sizes, range(IDM_THEME_FIRST, themeCount), range(IDM_SCALE_FIRST, scaleCount), range(IDM_LANGUAGE_FIRST, languageCount + 1) }) {
        may(group, group);
        if (group != modes) continue;
        for (const auto &reset : { bases, angles, sizes }) may(modes, reset);
    }
    may({ IDC_RADIO_HEX, IDC_RADIO_DEC, IDC_RADIO_OCT, IDC_RADIO_BIN }, bases);
    may({ IDC_RADIO_DEG, IDC_RADIO_RAD, IDC_RADIO_GRAD }, angles);
    may({ IDC_RADIO_QWORD, IDC_RADIO_DWORD, IDC_RADIO_WORD, IDC_RADIO_BYTE }, sizes);
    for (int id : { int(IDM_VIEW_GROUP), int(IDM_HISTORY), int(IDM_EXPRESSION), int(IDM_BITS) }) may({ id }, { id });

    std::function<std::vector<int>(const std::vector<Menu> &)> items = [&items](const std::vector<Menu> &menu) {
        std::vector<int> ids;
        for (const Menu &m : menu) {
            if (m.id) ids.push_back(m.id);
            const std::vector<int> sub = items(m.items);
            ids.insert(ids.end(), sub.begin(), sub.end());
        }
        return ids;
    };

    int wrong = 0;
    for (int session = 0; session < 150; session++) {
        Calculator c(int(rnd(4)), {}, languages()[rnd(languages().size())].code());
        std::string log;
        auto fail = [&](const std::string &what) { if (wrong++ < 10) FAIL_CHECK(what << " after" << log); };
        for (int step = 0; step < 120; step++) {
            const std::string lcd = c.lcd(), line = core_expression(), paren = core_paren(), memory = core_memory();
            const int history = core_history_count(), layout = core_layout(), menus = c.window.menuBuilds;
            const std::set<int> chosen = c.chosen();
            const bool statistics = c.window.statisticsOpen;
            std::vector<int> commands = items(c.window.menu);
            for (const Page *page : { &c.window.main, &c.window.statistics })
                if (page == &c.window.main || c.window.statisticsOpen)
                    for (const Control &control : page->controls)
                        for (Kind kind : { Kind::Button, Kind::Radio, Kind::Check, Kind::Bit, Kind::Broom }) if (control.kind == kind) commands.push_back(control.id);
            auto cannot = [&c](int id) { const auto i = c.window.state.find(id); return i != c.window.state.end() && !(i->second.enabled && i->second.visible); };
            commands.erase(std::remove_if(commands.begin(), commands.end(), cannot), commands.end());
            bool look = false;                              // the command changes only what the window looks like
            int id = 0;
            const size_t action = rnd(12);                  // 0..2: a key
            switch (action) {
            case 0: { KeyPress k; k.ch = char(33 + rnd(94)); log += std::string(" ") + k.ch; c.window.events->key(k); break; }
            case 1: { KeyPress k; k.key = int(rnd(130)); log += " key" + std::to_string(k.key); c.window.events->key(k); break; }
            case 2: { KeyPress k; k.ctrl = true; k.ch = char('A' + rnd(26)); log += std::string(" ^") + k.ch; c.window.events->key(k); break; }
            case 3: c.clipboard.contents = texts[rnd(texts.size())]; log += " paste:" + c.clipboard.contents; c.window.events->command(IDM_EDIT_PASTE); break;
            case 4: { const int n = int(rnd(6)) - 1; log += " history" + std::to_string(n); if (n < core_history_count()) c.window.events->choose(IDC_LIST_HISTORY, n); break; }
            case 5: { const int combo = IDC_COMBO_CATEGORY + int(rnd(3)); log += " combo"; c.window.events->choose(combo, int(rnd(20)) - 1); break; }
            case 6:
                log += " copy";
                c.window.events->command(IDM_EDIT_COPY);
                if (lcd != c.clipboard.contents && lcd != c.clipboard.contents + ",") fail("copied " + c.clipboard.contents);
                break;
            case 7: c.window.row = int(rnd(4)) - 1; if (c.window.statisticsOpen && c.window.row < calc_stat_count()) { log += " load"; c.window.events->command(IDC_BUTTON_LOAD); } c.window.row = -1; break;
            default:
                id = commands[rnd(commands.size())];
                log += " " + std::to_string(id);
                look = id == IDM_HISTORY || id == IDM_EXPRESSION || id == IDM_BITS || (id >= IDM_THEME_FIRST && id < IDM_THEME_FIRST + themeCount)
                    || (id >= IDM_SCALE_FIRST && id < IDM_SCALE_FIRST + scaleCount) || (id >= IDM_LANGUAGE_FIRST && id <= IDM_LANGUAGE_FIRST + languageCount);
                c.window.events->command(id);
            }
            const State &s = c.window.state;
            const bool error = isError(c.lcd());
            if (look && !(error && isError(lcd)) && c.lcd() != lcd) fail("the number was " + lcd + ", is " + c.lcd());
            if (look && (core_expression() != line || core_paren() != paren || core_memory() != memory || core_history_count() != history || core_layout() != layout))
                fail("the calculation has changed");
            if (c.lcd() != core_display()) fail("the window shows " + c.lcd());
            const std::set<int> after = c.chosen();
            std::set<int> changed;
            std::set_symmetric_difference(chosen.begin(), chosen.end(), after.begin(), after.end(), std::inserter(changed, changed.begin()));
            if (action > 2) {
                const std::set<int> &allowed = own[id];
                if (!std::includes(allowed.begin(), allowed.end(), changed.begin(), changed.end())) fail("another setting");
                if (allowed.size() == 1 && changed != allowed) fail("not switched");
                if (allowed.size() > 1 && allowed.count(id) && !after.count(id)) fail("not chosen");
                if (c.window.statisticsOpen != statistics && id != IDC_BUTTON_STA && !own[id].count(IDM_VIEW_STANDARD)) fail("the statistics window");
            }
            if (changed.empty() && c.window.menuBuilds != menus && (action < 3 || !own.count(id))) fail("the menu was built again");      // it may be open
            for (const Control &control : c.window.main.controls) {
                if (control.id == IDC_STATIC || control.kind == Kind::Bit) continue;
                const ItemState &i = s.at(control.id);
                if (i.checked != ((control.kind == Kind::Radio || control.kind == Kind::Check) && core_checked(control.id))) fail("a wrong button is chosen");
                if (control.kind == Kind::Button && control.id != IDC_BUTTON_DOT && (control.text.empty() || i.text != control.text)) fail("the text of a button");
            }
            const std::string now = c.lcd();
            for (int i = 0; i < 2; i++) c.window.events->command(IDM_VIEW_GROUP);
            if (c.lcd() != now) fail("with other groups there and back " + now + " is " + c.lcd());
            if (error && std::none_of(languages().begin(), languages().end(), [&c](const Language &l) { return c.window.menu.at(1).text == l("menu.view") && c.lcd() == l("error"); })) fail("the error in another language");
            // the number is a number
            std::string number = c.lcd();
            for (size_t i; (i = number.find("\xC2\xA0")) != std::string::npos; ) number.erase(i, 2);
            number.erase(std::remove(number.begin(), number.end(), ' '), number.end());
            std::replace(number.begin(), number.end(), ',', '.');
            double v;
            const char *digits = core_checked(IDC_RADIO_HEX) ? "0123456789ABCDEF" : core_checked(IDC_RADIO_OCT) ? "01234567" : "01";
            if (!error && (core_checked(IDC_RADIO_DEC) ? !toDouble(number, &v) || number.find('.') == std::string::npos
                                                       : number.empty() || number.find_first_not_of(digits) != std::string::npos)) fail("not a number: " + c.lcd());
            // one of every group is chosen
            if (!oneOf(s, IDM_THEME_FIRST, themeCount) || !oneOf(s, IDM_SCALE_FIRST, scaleCount) || !oneOf(s, IDM_LANGUAGE_FIRST, languageCount + 1)
                || s.at(IDM_VIEW_HEX).checked + s.at(IDM_VIEW_DEC).checked + s.at(IDM_VIEW_OCT).checked + s.at(IDM_VIEW_BIN).checked != 1
                || s.at(IDM_VIEW_STANDARD).checked + s.at(IDM_VIEW_SCIENTIFIC).checked + s.at(IDM_VIEW_RPN).checked + s.at(IDM_VIEW_CONVERSION).checked != 1) fail("not one choice");
            // the parts of the window are there exactly when they are switched on
            if ((s.count(IDC_LIST_HISTORY) == 1) != s.at(IDM_HISTORY).checked || (s.count(IDC_BIT_FIRST) == 1) != s.at(IDM_BITS).checked) fail("a panel");
            if (s.at(IDM_HISTORY).checked && int(s.at(IDC_LIST_HISTORY).list.size()) != core_history_count()) fail("the history");
            if (s.at(IDM_BITS).checked) {
                unsigned long long bits, shown = 0;
                const int n = core_bits(&bits);
                for (int i = 0; i < 64; i++) {
                    shown |= (unsigned long long)(s.at(IDC_BIT_FIRST + i).checked) << i;
                    if (s.at(IDC_BIT_FIRST + i).enabled != (i < n)) fail("the bits");
                }
                if (shown != bits) fail("the bits");
            }
            if (c.window.statisticsOpen != bool(core_enabled(IDC_BUTTON_DAT))) fail("the statistics");
            if (c.window.statisticsOpen && int(s.at(IDC_LIST_STAT).list.size()) != calc_stat_count()) fail("the statistics");
        }
        // the next start is as the last one was left
        c.window.events->closed(Form::Main);
        const State s = c.window.state;
        const int layout = core_layout();
        Calculator next(LAYOUT_STANDARD, c.settings.saved);
        if (core_layout() != layout) fail("another mode");
        for (int id : { int(IDM_HISTORY), int(IDM_EXPRESSION), int(IDM_BITS), int(IDM_VIEW_GROUP) }) if (next.checked(id) != s.at(id).checked) fail("another setting");
        for (int i = 0; i < themeCount; i++) if (next.checked(IDM_THEME_FIRST + i) != s.at(IDM_THEME_FIRST + i).checked) fail("another theme");
        for (int i = 0; i <= languageCount; i++) if (next.checked(IDM_LANGUAGE_FIRST + i) != s.at(IDM_LANGUAGE_FIRST + i).checked) fail("another language");
        for (int i = 0; i < scaleCount; i++) if (next.checked(IDM_SCALE_FIRST + i) != s.at(IDM_SCALE_FIRST + i).checked) fail("another scale");
        if (wrong > 10) break;
    }
    CHECK(wrong == 0);
}
