// The reader of shared/themes for frontends without style sheets of their own
#include "catch_amalgamated.hpp"
#include "stylesheet.h"
#include <fstream>
#include <initializer_list>
#include <sstream>

using namespace calc32;

namespace {
Part part(const char *element, const char *role = "", const std::string &states = "")
{
    Part p { element, role };
    p.hover = states.find("hover") != std::string::npos;
    p.pressed = states.find("pressed") != std::string::npos;
    p.checked = states.find("checked") != std::string::npos;
    p.disabled = states.find("disabled") != std::string::npos;
    return p;
}
const std::string head = "Theme { name: \"My theme\"; style: Fusion; window: #102030; text: #FFFFFF; disabled-text: #808080; }\n";
Color back(const StyleSheet &s, const Part &p) { const Look l = s.look(p); return l.background.kind == Fill::Plain ? l.background.stops[0].second : 0xFFFFFFFF; }
}

TEST_CASE("the block Theme")
{
    const StyleSheet s(head);
    CHECK(s.name() == "My theme");
    CHECK(s.style() == "Fusion");
    CHECK(s.palette("window") == 0x102030);
    CHECK(s.palette("nothing") == 0);
    const Look look = s.look(part("QPushButton"));                          // no rule: the colours of the theme, the rest is up to the frontend
    CHECK(look.color == 0xFFFFFF);
    CHECK(look.border == -1);
    CHECK(look.background.kind == Fill::None);
    CHECK_FALSE(look.bold);
    CHECK(s.look(part("QPushButton", "", "disabled")).color == 0x808080);
}

TEST_CASE("properties")
{
    const StyleSheet s(head + R"(
        /* a comment { with: braces; } */
        QPushButton { background: #010203; border: 2px solid palette(window); border-radius: 6px; color: #040506; font-weight: bold }
        QComboBox { border: 0px; } QComboBox:hover { border-color: #0A0B0C; }
        QComboBox::down-arrow { border-left: 4px solid #111111; border-top: 5px solid #C4C6CB; }
        QFrame { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #FF0000, stop:0.25 palette(window), stop:1 #0000FF); }
        QCheckBox::indicator { background: qradialgradient(cx:0.5,cy:0.5,radius:0.5,fx:0.5,fy:0.5, stop:0 #000001, stop:1 #000002); })");
    Look l = s.look(part("QPushButton"));
    CHECK(back(s, part("QPushButton")) == 0x010203);
    CHECK((l.border == 2 && l.borderColor == 0x102030 && l.radius == 6 && l.color == 0x040506 && l.bold));
    l = s.look(part("QComboBox", "", "hover"));
    CHECK((l.border == 0 && l.borderColor == 0x0A0B0C));
    l = s.look(part("QComboBox::down-arrow"));
    CHECK((l.border == 5 && l.borderColor == 0xC4C6CB));
    l = s.look(part("QFrame"));
    CHECK(l.background.kind == Fill::Linear);
    CHECK(l.background.stops == std::vector<std::pair<double, Color>> { { 0, 0xFF0000 }, { 0.25, 0x102030 }, { 1, 0x0000FF } });
    CHECK(s.look(part("QCheckBox::indicator")).background.kind == Fill::Radial);
    CHECK(s.look(part("QCheckBox")).background.kind == Fill::None);         // the box is not the check box
}

// The order of Qt: the more exact rule counts, of two equal ones the later
TEST_CASE("which rule counts")
{
    const StyleSheet s(head + R"(
        QPushButton[role="digit"]:hover { background: #000005; }
        QPushButton[role="digit"], QPushButton[role="clear"] { background: #000002; }
        QPushButton:hover { background: #000003; }
        QPushButton { background: #000001; color: #00000A; }
        QPushButton:disabled { background: #000004; }
        QPushButton[role="bit"]:checked { background: #000006; }
        QLabel[number="true"] { font-weight: bold; }
        #expression { color: #000007; })");
    CHECK(back(s, part("QPushButton", "memory")) == 1);
    CHECK(back(s, part("QPushButton", "digit")) == 2);
    CHECK(back(s, part("QPushButton", "clear")) == 2);
    CHECK(back(s, part("QPushButton", "memory", "hover")) == 3);
    CHECK(back(s, part("QPushButton", "clear", "hover")) == 3);             // equal, and later
    CHECK(back(s, part("QPushButton", "digit", "hover")) == 5);
    CHECK(back(s, part("QPushButton", "digit", "disabled")) == 4);
    CHECK(back(s, part("QPushButton", "digit", "disabled hover")) == 4);    // one that cannot be pressed does not answer to the mouse
    CHECK(back(s, part("QPushButton", "bit")) == 1);
    CHECK(back(s, part("QPushButton", "bit", "checked")) == 6);
    CHECK(s.look(part("QPushButton", "digit", "hover")).color == 0x0A);     // what a rule does not say comes from the others
    Part number = part("QLabel");
    CHECK_FALSE(s.look(number).bold);
    number.number = true;
    CHECK(s.look(number).bold);
    CHECK(s.look(part("#expression")).color == 7);
}

TEST_CASE("a broken file")
{
    for (const char *text : { "", "{", "}", "Theme", "Theme {", "Theme { window", "Theme { window: }", "A { background: }", "A { border: ; }", "A { color: palette(; }",
                              "A[role { color: #1; }", "A[ { }", "A: { }", "A:: { }", "/* A { }", "A { background: qlineargradient(", "A { background: qlineargradient(stop:, stop:1); }" }) {
        INFO(text);
        const StyleSheet s(text);
        s.look(part("A", "", "hover"));
        s.palette("window");
        SUCCEED();
    }
}

// Everything in the files is understood: no colour that is not one, nothing left out
TEST_CASE("the themes of the program")
{
    for (const char *name : { "classic", "dark", "light", "modern-dark", "modern-light" }) {
        INFO(name);
        std::ifstream file(std::string(TEST_DATA) + "/../shared/themes/" + name + ".qss");
        std::stringstream text;
        text << file.rdbuf();
        const StyleSheet s(text.str());
        CHECK_FALSE(s.name().empty());
        CHECK(s.palette("text") != s.palette("window"));
        CHECK(s.palette("highlight") != s.palette("highlighted-text"));
        for (const char *role : { "digit", "operator", "equals", "function", "simple", "memory", "clear", "statistics" })
            for (const char *state : { "", "hover", "pressed", "disabled" }) {
                INFO(role << " " << state);
                const Look l = s.look(part("QPushButton", role, state));
                CHECK((l.background.kind != Fill::Linear || l.background.stops.size() >= 2));
                for (const auto &stop : l.background.stops) CHECK(stop.second != l.color);      // it can be read
            }
        CHECK(s.look(part("QPushButton", "bit", "checked")).background.stops != s.look(part("QPushButton", "bit")).background.stops);
        CHECK(s.look(part("#expression")).color != 0);
    }
}
