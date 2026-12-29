// Reads the files of shared/themes for frontends whose library has no style sheets. It knows what the themes use, no more:
// which properties these are is in docs/development.md, and the tests keep to it.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace calc32 {

using Color = unsigned;                         // 0xRRGGBB

struct Fill {
    enum Kind { None, Plain, Linear, Radial } kind = None;      // None: the style of the window library draws it
    std::vector<std::pair<double, Color>> stops;                // from the top to the bottom, or from the middle to the edge
};

struct Look {                                   // sizes are pixels at 100%
    Fill background;
    int border = -1;                            // -1: the theme does not say
    Color borderColor = 0;
    int radius = 0;
    Color color = 0;
    bool bold = false;
};

// What is to be drawn: { "QPushButton", "digit" }, { "QCheckBox::indicator" }, { "#expression" }
struct Part {
    std::string element, role = {};
    bool hover = false, pressed = false, checked = false, disabled = false;
    bool number = false;                        // QLabel[number="true"]
};

class StyleSheet {
public:
    explicit StyleSheet(const std::string &text);
    std::string name() const  { return value("name"); }
    std::string style() const { return value("style"); }
    Color palette(const std::string &key) const;                // "window", "highlighted-text"
    Look look(const Part &part) const;          // of all rules that fit: the more exact one counts, of equal ones the later

private:
    struct Rule {
        std::string element;
        std::map<std::string, std::string> attributes;
        std::vector<std::string> states;
        std::vector<std::pair<std::string, std::string>> properties;
        int weight = 0;
    };
    std::string value(const std::string &key) const;
    Color color(const std::string &text) const;
    void apply(Look &look, const std::string &property, const std::string &value) const;

    std::map<std::string, std::string> m_theme; // the block "Theme"
    std::vector<Rule> m_rules;                  // from the least exact to the most exact
};

} // namespace calc32
