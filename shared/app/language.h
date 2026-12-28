// The languages of the interface: one file each in shared/languages, "key = text". A new file there is a new language in the menu
#pragma once
#include <map>
#include <string>
#include <vector>

namespace calc32 {

class Language {
public:
    Language(std::string code, const std::string &file);
    std::string operator()(const std::string &key) const;   // without a text here: the English one; a word that is no key: itself
    const std::string &code() const { return m_code; }      // the name of the file: "ru", "pt_BR"
    const std::map<std::string, std::string> &texts() const { return m_texts; }

private:
    std::string m_code;
    std::map<std::string, std::string> m_texts;
};

const std::vector<Language> &languages();                   // sorted by their own names; there is always "en"
// "ru_RU" finds "ru", "pt_AO" finds "pt_BR"; nullptr: none
const Language *findLanguage(const std::string &code, const std::vector<Language> &all = languages());

// "Énergie" -> "Energie", for sorting: the letters from À to ÿ, which are C3 80 to C3 BF in UTF-8
std::string plainLetters(const std::string &s);

// 'A' to 'F' for a letter at the same place of a keyboard that is not Latin, 0 for every other. In capitals.
// The keyboard need not have the language of the interface, but that one is asked first
char hexDigit(const std::string &letter, const Language &first);

} // namespace calc32
