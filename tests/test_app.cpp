// Behaviour of the window without a window library: the calculator talks to a fake window, clipboard and settings.
#include "app.h"
#include "layout.h"
#include "themes.h"
#include "calc_core.h"
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <algorithm>
#include <cmath>

using namespace calc32;

namespace {
struct FakeWindow : Window {
    Events *events = nullptr;
    std::string theme, about, selection, question;
    bool answer = false;
    int restarts = 0;
    Page main, statistics;
    std::vector<Menu> menu;
    State state;
    bool statisticsOpen = false;
    int row = -1, builds = 0, statisticsBuilds = 0, focused = 0;
    Form active = Form::Main;
    std::vector<int> flashed;

    void setEvents(Events *e) override { events = e; }
    void setTheme(const Theme &t) override { theme = t.key; }
    void buildForm(Form form, const Page &page) override
    {
        if (form == Form::Main) { main = page; builds++; } else { statistics = page; statisticsOpen = true; statisticsBuilds++; }
        active = form;
    }
    void closeStatistics() override { statisticsOpen = false; }
    void activateForm(Form form) override { active = form; }
    void focusKeys() override { focused++; }
    void buildMenu(const std::vector<Menu> &m) override { menu = m; }
    void showState(const State &s) override { state = s; }
    void flashButton(int id) override { flashed.push_back(id); }
    void showAbout(const std::string &name, const std::string &version, const std::string &text) override { about = name + " " + version + "\n" + text; }
    bool ask(const std::string &, const std::string &text, const std::string &yes, const std::string &no) override
    {
        question = text + "|" + yes + "|" + no;
        return answer;
    }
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

// The calculator and its fake surroundings; the scenarios only do what a user can do
struct Calculator {
    FakeWindow window;
    FakeClipboard clipboard;
    FakeSettings settings;
    App app;

    explicit Calculator(int layout = LAYOUT_STANDARD, std::map<std::string, std::string> saved = {}, bool russian = true)
        : app(window, clipboard, settings, { ",", "\xC2\xA0", russian, "Toolkit 1.0" })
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
};
}

TEST_CASE("start")
{
    SECTION("the first time") {
        FakeWindow w; FakeClipboard c; FakeSettings s;
        App app(w, c, s, { ".", ",", false, "" });
        app.start();
        CHECK(core_layout() == LAYOUT_STANDARD);
        CHECK(w.theme == "light");
        CHECK(w.state.at(IDC_TEXT_OUTPUT).text == "0.");
        CHECK(w.state.at(IDC_BUTTON_DOT).text == ".");
        CHECK(w.menu.at(1).text == "&View");
        CHECK_FALSE(w.state.at(IDM_VIEW_GROUP).checked);
        CHECK(w.main.title == "Calc32");
    }
    SECTION("with saved settings") {
        Calculator c(LAYOUT_SCIENTIFIC, { { "theme", "dark" }, { "language", "en" }, { "UseSep", "true" } });
        CHECK(core_layout() == LAYOUT_SCIENTIFIC);
        CHECK(c.window.theme == "dark");
        CHECK(c.inMenu("Scientific"));
        CHECK(c.checked(IDM_VIEW_GROUP));
        CHECK(c.checked(IDM_THEME_FIRST + 1));
        CHECK_FALSE(c.checked(IDM_THEME_FIRST));
        CHECK(c.checked(IDM_LANGUAGE_FIRST + 2));
    }
    SECTION("digits are not grouped if saved so") {
        Calculator c(LAYOUT_STANDARD, { { "UseSep", "false" } });
        CHECK_FALSE(c.checked(IDM_VIEW_GROUP));
    }
    SECTION("with damaged settings") {
        Calculator c(77, { { "theme", "no such theme" }, { "language", "xx" } });
        CHECK(core_layout() == LAYOUT_CONVERSION);
        CHECK(c.window.theme == "light");
        CHECK(c.checked(IDM_LANGUAGE_FIRST));               // as in the system
        CHECK(c.inMenu("Обычный"));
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
        c.key(CORE_KEY_ESCAPE);
        KeyPress five; five.ch = '5'; five.repeat = true;
        c.window.events->key(five); c.window.events->key(five);
        CHECK(c.lcd() == "55,");                            // digits repeat
        c.key(CORE_KEY_BACK, true);
        CHECK(c.lcd() == "5,");                             // so does Backspace
        c.type("+");
        KeyPress equals; equals.ch = '=';
        c.window.events->key(equals);
        CHECK(c.lcd() == "10,");
        equals.repeat = true;
        CHECK(c.window.events->key(equals));                // used, but nothing happens
        CHECK(c.lcd() == "10,");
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
    CHECK(c.window.about.find("Calc32 " CALC_VERSION "\n") == 0);
    CHECK(c.window.about.find("Toolkit 1.0") != std::string::npos);
    c.choose("English");
    c.choose("About");
    CHECK(c.window.about.find("GNU LGPL 2.1 or later. Toolkit 1.0.") != std::string::npos);
}

// The menu that does not fit under the menu bar is moved by Wayland, and Qt loses the mouse: View must not grow
TEST_CASE("menu height")
{
    for (int layout = 0; layout < 3; layout++) for (bool decimal : { true, false }) for (bool russian : { false, true }) {
        const std::vector<Menu> bar = menuBar(layout, decimal, russian);
        const bool constants = layout == LAYOUT_SCIENTIFIC;
        REQUIRE(bar.size() == (constants ? 5 : 4));
        const Menu &options = bar[bar.size() - 2];
        CHECK((bar[2].text == (russian ? "&Константы" : "&Constants")) == constants);
        CHECK(options.text == (russian ? "П&араметры" : "&Options"));
        CHECK(options.items.size() == 7);                    // three submenus, a separator, History, Expression line, Bits
        for (const Menu &menu : bar)
            CHECK(std::count_if(menu.items.begin(), menu.items.end(), [](const Menu &m) { return !m.text.empty(); }) <= 12);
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

    // every item gives a number, the expression has its symbol
    int items = 0;
    for (const char *language : { "English", "Русский" }) {
        c.choose(language);
        const std::vector<Menu> groups = c.window.menu.at(2).items;
        CHECK(groups.size() == 5);
        for (const Menu &group : groups) {
            CHECK((group.id == 0 && !group.text.empty()));
            for (const Menu &m : group.items) {
                INFO(m.text);
                c.key(CORE_KEY_ESCAPE);
                c.type("2*");
                c.window.events->command(m.id);
                CHECK(c.lcd() != "0,");
                const std::string symbol = line().substr(4);
                CHECK(line().substr(0, 4) == "2 * ");
                CHECK(m.text.size() > symbol.size() + 3);
                CHECK(m.text.substr(m.text.size() - symbol.size() - 3) == " (" + symbol + ")");
                CHECK(m.checkable == false);
                items++;
            }
        }
    }
    CHECK(items == 2 * 18);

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

TEST_CASE("unit conversion")
{
    Calculator c(LAYOUT_CONVERSION);
    int focused = c.window.focused;
    c.pick(IDC_COMBO_CATEGORY, "Длина");
    CHECK(c.window.focused == focused + 1);                 // the next digit goes to the calculator, not to the list
    CHECK(c.picked(IDC_COMBO_FROM) == c.window.state.at(IDC_COMBO_FROM).list.front());
    c.pick(IDC_COMBO_FROM, "миля");
    c.pick(IDC_COMBO_TO, "километр");
    c.type("2");
    SECTION("convert") {
        focused = c.window.focused;
        c.press(IDC_BUTTON_CONVERT);
        CHECK(c.window.focused == focused + 1);
        CHECK(c.lcd() == "3,218688");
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
    for (size_t i = 0; i < list.size(); i++) {              // every unit of every category has a name
        c.window.events->choose(IDC_COMBO_CATEGORY, int(i));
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
        w.events->command(IDC_BUTTON_CAD);   CHECK(w.state.at(IDC_LIST_STAT).list.empty());
        w.active = Form::Statistics;
        w.events->command(IDC_BUTTON_RET);   CHECK(w.active == Form::Main);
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
        w.events->closed(Form::Statistics);
        CHECK_FALSE(c.enabled(IDC_BUTTON_AVE));
        CHECK(calc_stat_count() == 0);
    }
    SECTION("another mode closes it") {
        c.choose("Обычный");
        CHECK_FALSE(w.statisticsOpen);
        CHECK(calc_stat_count() == 0);
    }
}

TEST_CASE("themes")
{
    Calculator c;
    c.type("42");
    for (int t = themeCount - 1; t >= 0; t--) {
        c.choose(themeTitle(t, true));
        CHECK(c.window.theme == themes[t].key);
        CHECK(c.settings.saved["theme"] == themes[t].key);
        for (int i = 0; i < themeCount; i++) CHECK(c.checked(IDM_THEME_FIRST + i) == (i == t));
        CHECK(c.lcd() == "42,");
    }
}

TEST_CASE("scale")
{
    Calculator c;
    FakeWindow &w = c.window;
    c.type("42");
    CHECK(c.checked(IDM_SCALE_FIRST));

    c.choose("150%");                                       // the user answers "later"
    CHECK(w.question.find("после перезапуска") != std::string::npos);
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
    CHECK(w.question.find("|Restart now|Later") != std::string::npos);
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

    c.press(IDC_BUTTON_CLEAR_HISTORY);
    CHECK(lines().empty());
    CHECK(!c.enabled(IDC_BUTTON_CLEAR_HISTORY));            // nothing to clear
    CHECK(c.lcd() == "100");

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
    c.choose("Русский");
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

// nothing overlaps and nothing sticks out of the window
TEST_CASE("layout")
{
    auto bottomOf = [](const Page &page) {                  // of the lowest button
        int bottom = 0;
        for (const Control &c : page.controls) if (c.kind == Kind::Button) bottom = std::max(bottom, c.rect.y + c.rect.h);
        return bottom;
    };
    for (int layout = 0; layout < 3; layout++) for (bool russian : { false, true }) for (bool hex : { false, true }) {
        if (hex && layout != LAYOUT_SCIENTIFIC) continue;
        core_reset();
        core_set_layout(layout);
        if (hex) core_press(IDC_RADIO_HEX);
        const Page plain = mainPage(layout, russian, false, false, false);
        for (bool expression : { false, true }) for (bool bits : { false, true }) {
            INFO("mode " << layout << ", expression " << expression << ", bits " << bits);
            const Page main = mainPage(layout, russian, false, expression, bits);
            Page wide = mainPage(layout, russian, true, expression, bits);
            // the expression line makes the display higher, the bits are below it; both move the rest down
            const int line = expression ? 16 : 0, panel = main.height - plain.height - line;
            CHECK((panel > 0) == bits);
            CHECK(main.width == plain.width);
            REQUIRE(main.controls.size() == plain.controls.size() + (bits ? 64 + 8 : 0));
            for (size_t i = 0; i < plain.controls.size(); i++) {
                const Control &a = plain.controls[i], &b = main.controls[i];
                const bool display = a.kind == Kind::Display;
                CHECK((a.id == b.id && a.rect.x == b.rect.x && a.rect.w == b.rect.w));
                CHECK(b.rect.y == a.rect.y + (display ? 0 : line + panel));
                CHECK(b.rect.h == a.rect.h + (display ? line : 0));
                CHECK(b.expression == (display && expression));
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
            for (size_t i = main.controls.size(); i < wide.controls.size(); i++) CHECK(wide.controls[i].rect.x >= main.width);
            // the list is as high as everything to the left of it; the broom belongs to the menu bar, its place is in the list
            const Control &list = wide.controls[main.controls.size()], broom = wide.controls.back();
            REQUIRE(list.kind == Kind::History);
            REQUIRE(broom.kind == Kind::Broom);
            CHECK(broom.text == (russian ? "Очистить журнал" : "Clear history"));
            CHECK(list.rect.y + list.rect.h == bottom);
            CHECK(broom.rect.x > list.rect.x);
            CHECK(broom.rect.x + broom.rect.w < list.rect.x + list.rect.w);
            CHECK(broom.rect.y > list.rect.y);
            CHECK(broom.rect.y + broom.rect.h < bottom);
            wide.controls.pop_back();
            for (const Page &page : { main, wide, statisticsPage(russian) }) {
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
