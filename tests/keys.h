// "2 + 2 * 2 =" -> button presses. Shared by the tests; standard library only.
#pragma once
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "calc_core.h"

inline int keyId(const std::string &k)
{
    static const std::map<std::string, int> t = {
        { "0", IDC_BUTTON_0 }, { "1", IDC_BUTTON_1 }, { "2", IDC_BUTTON_2 }, { "3", IDC_BUTTON_3 },
        { "4", IDC_BUTTON_4 }, { "5", IDC_BUTTON_5 }, { "6", IDC_BUTTON_6 }, { "7", IDC_BUTTON_7 },
        { "8", IDC_BUTTON_8 }, { "9", IDC_BUTTON_9 }, { "A", IDC_BUTTON_A }, { "B", IDC_BUTTON_B },
        { "C", IDC_BUTTON_C }, { "D", IDC_BUTTON_D }, { "E", IDC_BUTTON_E }, { "F", IDC_BUTTON_F },
        { ".", IDC_BUTTON_DOT }, { "+", IDC_BUTTON_ADD }, { "-", IDC_BUTTON_SUB }, { "*", IDC_BUTTON_MULT },
        { "/", IDC_BUTTON_DIV }, { "=", IDC_BUTTON_EQU }, { "%", IDC_BUTTON_PERCENT }, { "neg", IDC_BUTTON_SIGN },
        { "back", IDC_BUTTON_BACK }, { "ce", IDC_BUTTON_CE }, { "c", IDC_BUTTON_CANC }, { "mc", IDC_BUTTON_MC },
        { "mr", IDC_BUTTON_MR }, { "ms", IDC_BUTTON_MS }, { "m+", IDC_BUTTON_MP }, { "sqrt", IDC_BUTTON_SQRT },
        { "1/x", IDC_BUTTON_RX }, { "(", IDC_BUTTON_LEFTPAR }, { ")", IDC_BUTTON_RIGHTPAR }, { "mod", IDC_BUTTON_MOD },
        { "and", IDC_BUTTON_AND }, { "or", IDC_BUTTON_OR }, { "xor", IDC_BUTTON_XOR }, { "lsh", IDC_BUTTON_LSH },
        { "not", IDC_BUTTON_NOT }, { "int", IDC_BUTTON_INT }, { "x^y", IDC_BUTTON_XeY }, { "x^2", IDC_BUTTON_Xe2 },
        { "x^3", IDC_BUTTON_Xe3 }, { "n!", IDC_BUTTON_NF }, { "exp", IDC_BUTTON_EXP }, { "fe", IDC_BUTTON_FE },
        { "dms", IDC_BUTTON_DMS }, { "sin", IDC_BUTTON_SIN }, { "cos", IDC_BUTTON_COS }, { "tan", IDC_BUTTON_TAN },
        { "ln", IDC_BUTTON_LN }, { "log", IDC_BUTTON_LOG }, { "pi", IDC_BUTTON_PI }, { "inv", IDC_CHECK_INV },
        { "hyp", IDC_CHECK_HYP }, { "hex", IDC_RADIO_HEX }, { "dec", IDC_RADIO_DEC }, { "oct", IDC_RADIO_OCT },
        { "bin", IDC_RADIO_BIN }, { "deg", IDC_RADIO_DEG }, { "rad", IDC_RADIO_RAD }, { "grad", IDC_RADIO_GRAD },
        { "qword", IDC_RADIO_QWORD }, { "dword", IDC_RADIO_DWORD }, { "word", IDC_RADIO_WORD },
        { "byte", IDC_RADIO_BYTE }, { "dat", IDC_BUTTON_DAT }, { "ave", IDC_BUTTON_AVE }, { "sum", IDC_BUTTON_SUM },
        { "s", IDC_BUTTON_S }, { "enter", IDC_BUTTON_EQU }, { "swap", IDC_BUTTON_SWAP }, { "drop", IDC_BUTTON_DROP },
    };
    if (k.size() > 1 && k[0] == '@') return IDC_BIT_FIRST + std::atoi(k.c_str() + 1);       // "@12": bit 12 of the number
    const auto i = t.find(k);
    if (i == t.end()) throw std::invalid_argument("unknown key " + k);
    return i->second;
}

// Numbers may be written together: "360 sin"; hex letters must be separated by spaces: "F F"
inline std::vector<std::string> splitKeys(const std::string &s)
{
    std::vector<std::string> out;
    std::istringstream in(s);
    for (std::string t; in >> t;) {
        if (t.size() > 1 && std::isdigit((unsigned char)t[0]) && t != "1/x")
            for (char c : t) out.emplace_back(1, c);
        else out.push_back(t);
    }
    return out;
}

// Keeps empty parts: "a||b" -> "a", "", "b"
inline std::vector<std::string> split(const std::string &s, char separator)
{
    std::vector<std::string> out(1);
    for (char c : s) {
        if (c == separator) out.emplace_back();
        else out.back() += c;
    }
    return out;
}

inline bool endsWith(const std::string &s, const std::string &tail)
{
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

// The whole text is a number. Expects the "C" locale, which every program starts with
inline bool toDouble(const std::string &s, double *value)
{
    char *end = nullptr;
    *value = std::strtod(s.c_str(), &end);
    return !s.empty() && *end == '\0';
}

// With the buttons of the scientific mode
inline void paste(const std::string &text)
{
    core_paste(text.c_str(), [](int idc, void *) { return int(idc != IDC_BUTTON_SQRT && idc != IDC_BUTTON_PERCENT); }, nullptr);
}

// Known state before every test
inline void prepare(int fixes = 1)
{
    calc_fixes = fixes;
    core_reset();
    core_set_locale(".", ",");
    core_set_grouping(0);
    core_set_error_text("Error");
}
