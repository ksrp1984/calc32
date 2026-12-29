#include "stylesheet.h"
#include <algorithm>
#include <cstdlib>

namespace calc32 {

static std::string trimmed(const std::string &s)
{
    const size_t first = s.find_first_not_of(" \t\r\n"), last = s.find_last_not_of(" \t\r\n");
    return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
}

// At the separators that are not in parentheses: "a, rgb(1, 2)" are two parts
static std::vector<std::string> split(const std::string &s, char separator)
{
    std::vector<std::string> parts(1);
    int depth = 0;
    for (char c : s) {
        depth += (c == '(') - (c == ')');
        if (c == separator && !depth) parts.emplace_back();
        else                          parts.back() += c;
    }
    for (std::string &p : parts) p = trimmed(p);
    parts.erase(std::remove(parts.begin(), parts.end(), std::string()), parts.end());
    return parts;
}

static std::string withoutComments(std::string s)
{
    for (size_t from; (from = s.find("/*")) != std::string::npos; ) {
        const size_t to = s.find("*/", from + 2);
        s.erase(from, to == std::string::npos ? std::string::npos : to + 2 - from);
    }
    return s;
}

static std::vector<std::pair<std::string, std::string>> properties(const std::string &block)
{
    std::vector<std::pair<std::string, std::string>> list;
    for (const std::string &line : split(block, ';')) {
        const size_t colon = line.find(':');
        if (colon != std::string::npos) list.emplace_back(trimmed(line.substr(0, colon)), trimmed(line.substr(colon + 1)));
    }
    return list;
}

StyleSheet::StyleSheet(const std::string &text)
{
    const std::string css = withoutComments(text);
    for (size_t at = 0, open, close; (open = css.find('{', at)) != std::string::npos; at = close + 1) {
        close = std::min(css.find('}', open), css.size() - 1);
        const auto list = properties(css.substr(open + 1, close - open - 1));
        for (const std::string &selector : split(css.substr(at, open - at), ',')) {
            if (selector == "Theme") {
                for (auto p : list) { p.second.erase(std::remove(p.second.begin(), p.second.end(), '"'), p.second.end()); m_theme[p.first] = p.second; }
                continue;
            }
            // QPushButton[role="digit"]:hover, QCheckBox::indicator:checked
            Rule rule;
            rule.properties = list;
            size_t i = std::min(selector.find_first_of("[:"), selector.size());
            rule.element = selector.substr(0, i);
            while (i < selector.size()) {
                const bool attribute = selector[i] == '[', part = selector.compare(i, 2, "::") == 0;
                const size_t from = i + (part ? 2 : 1), end = std::min(attribute ? selector.find(']', from) : selector.find_first_of("[:", from), selector.size());
                const std::string word = selector.substr(from, end - from);
                if (attribute) {
                    const size_t equals = std::min(word.find('='), word.size());
                    std::string wanted = word.substr(std::min(equals + 1, word.size()));
                    wanted.erase(std::remove(wanted.begin(), wanted.end(), '"'), wanted.end());
                    rule.attributes[word.substr(0, equals)] = wanted;
                } else if (part) {
                    rule.element += "::" + word;
                } else {
                    rule.states.push_back(word);
                }
                i = end + attribute;
            }
            rule.weight = int(rule.attributes.size() + rule.states.size());
            m_rules.push_back(rule);
        }
    }
    std::stable_sort(m_rules.begin(), m_rules.end(), [](const Rule &a, const Rule &b) { return a.weight < b.weight; });
}

std::string StyleSheet::value(const std::string &key) const
{
    const auto found = m_theme.find(key);
    return found == m_theme.end() ? std::string() : found->second;
}

Color StyleSheet::palette(const std::string &key) const { return color(value(key)); }

// #RRGGBB or palette(window)
Color StyleSheet::color(const std::string &text) const
{
    if (!text.empty() && text[0] == '#') return Color(std::strtoul(text.c_str() + 1, nullptr, 16));
    if (text.compare(0, 8, "palette(") == 0 && text.back() == ')') {
        const std::string found = value(text.substr(8, text.size() - 9));
        if (!found.empty() && found[0] == '#') return color(found);
    }
    return 0;
}

void StyleSheet::apply(Look &look, const std::string &property, const std::string &value) const
{
    if (property == "color")              look.color = color(value);
    else if (property == "font-weight")   look.bold = value == "bold";
    else if (property == "border-radius") look.radius = std::atoi(value.c_str());
    else if (property == "border-color")  look.borderColor = color(value);
    else if (property == "border" || property == "border-top") {      // "1px solid #112233"; the arrow of a list is a border-top
        const std::vector<std::string> words = split(value, ' ');
        look.border = words.empty() ? 0 : std::atoi(words[0].c_str());
        if (words.size() > 2) look.borderColor = color(words[2]);
    } else if (property == "background") {
        look.background = {};
        const size_t open = value.find("gradient(");
        if (open == std::string::npos) { look.background.kind = Fill::Plain; look.background.stops = { { 0, color(value) } }; return; }
        look.background.kind = value.compare(0, 7, "qradial") == 0 ? Fill::Radial : Fill::Linear;
        for (const std::string &part : split(value.substr(open + 9, value.rfind(')') - open - 9), ',')) {
            if (part.compare(0, 5, "stop:") != 0) continue;             // a linear one always goes from the top to the bottom
            const std::vector<std::string> words = split(part.substr(5), ' ');
            if (words.size() == 2) look.background.stops.emplace_back(std::atof(words[0].c_str()), color(words[1]));
        }
    }
}

Look StyleSheet::look(const Part &part) const
{
    Look look;
    look.color = palette(part.disabled ? "disabled-text" : "text");
    auto fits = [&part](const Rule &rule) {
        if (rule.element != part.element) return false;
        for (const auto &a : rule.attributes)
            if (a.first == "role" ? a.second != part.role : a.first == "number" ? (a.second == "true") != part.number : true) return false;
        return std::all_of(rule.states.begin(), rule.states.end(), [&part](const std::string &s) {
            return s == "hover" ? part.hover && !part.disabled : s == "pressed" ? part.pressed && !part.disabled : s == "checked" ? part.checked : s == "disabled" && part.disabled;
        });
    };
    for (const Rule &rule : m_rules)
        if (fits(rule)) for (const auto &p : rule.properties) apply(look, p.first, p.second);
    return look;
}

} // namespace calc32
