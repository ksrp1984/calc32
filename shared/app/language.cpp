#include "language.h"
#include <algorithm>
#include <sstream>

namespace calc32 {

struct LanguageFile { const char *code, *text; };
extern const LanguageFile languageFiles[];                  // made by CMake from shared/languages; the last one is empty

static std::string trimmed(const std::string &s)
{
    const size_t first = s.find_first_not_of(" \t\r"), last = s.find_last_not_of(" \t\r");
    return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
}

Language::Language(std::string code, const std::string &file) : m_code(std::move(code))
{
    std::istringstream lines(file);
    for (std::string line; std::getline(lines, line); ) {
        const size_t equals = line.find('=');
        const std::string key = trimmed(line.substr(0, equals));
        if (key.empty() || key[0] == '#' || equals == std::string::npos) continue;
        std::string text = trimmed(line.substr(equals + 1));
        for (size_t i; (i = text.find("\\n")) != std::string::npos; ) text.replace(i, 2, "\n");
        if (!text.empty()) m_texts[key] = text;
    }
}

std::string Language::operator()(const std::string &key) const
{
    static const Language &english = *findLanguage("en");
    for (const Language *l : { this, &english }) {
        const auto text = l->m_texts.find(key);
        if (text != l->m_texts.end()) return text->second;
    }
    return key;
}

const std::vector<Language> &languages()
{
    static const std::vector<Language> all = [] {
        std::vector<Language> list;
        for (const LanguageFile *f = languageFiles; f->code; f++) list.emplace_back(f->code, f->text);
        auto name = [](const Language &l) { const auto n = l.texts().find("language"); return n == l.texts().end() ? l.code() : n->second; };
        std::sort(list.begin(), list.end(), [name](const Language &a, const Language &b) { return name(a) < name(b); });
        return list;
    }();
    return all;
}

const Language *findLanguage(const std::string &code, const std::vector<Language> &all)
{
    auto family = [](const std::string &c) { return c.substr(0, c.find('_')); };
    for (const Language &l : all) if (l.code() == code) return &l;
    for (const Language &l : all) if (family(l.code()) == family(code)) return &l;
    return nullptr;
}

std::string plainLetters(const std::string &s)
{
    static const char plain[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    std::string result;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '\xC3' && i + 1 < s.size()) result += plain[(unsigned char)s[++i] & 0x3F];
        else                                    result += s[i];
    return result;
}

char hexDigit(const std::string &letter, const Language &first)
{
    std::vector<const Language *> order = { &first };
    for (const Language &l : languages()) order.push_back(&l);
    for (const Language *l : order) {
        const auto letters = l->texts().find("hex");
        if (letters == l->texts().end()) continue;
        std::istringstream all(letters->second);
        char digit = 'A';
        for (std::string s; all >> s && digit <= 'F'; digit++) if (s == letter) return digit;
    }
    return 0;
}

} // namespace calc32
