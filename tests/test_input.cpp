// Typing and pasting numbers.
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <algorithm>
#include <ctime>
#include <cmath>
#include <cstring>
#include <random>

static const int S = LAYOUT_STANDARD, I = LAYOUT_SCIENTIFIC;

// false: one of the keys cannot be pressed in this mode
static bool press(const std::string &keys)
{
    bool all = true;
    for (const std::string &k : splitKeys(keys)) if (!core_press(keyId(k))) all = false;
    return all;
}

static std::string run(int layout, const std::string &keys)
{
    prepare();
    core_set_layout(layout);
    core_stat_open(1);
    press(keys);
    return core_display();
}

static std::string line() { return core_expression(); }

static std::string copied()
{
    char text[1100];
    core_copy_text(text, sizeof(text));
    return text;
}

static const struct { const char *keys, *display; } typed[] = {
    // the exponent: its sign can come before the digits, there are four of them at most
    { "1 exp", "1.e+0" },               { "1 exp 5", "1.e+5" },             { "1 exp neg", "1.e-0" },
    { "1 exp neg 5", "1.e-5" },         { "1 exp 5 neg", "1.e-5" },         { "1 exp 5 neg 3", "1.e-53" },
    { "1 exp 5 neg neg", "1.e+5" },     { "1 exp neg neg 5", "1.e+5" },     { "1.5 exp neg 2 =", "0.015" },
    { "1 exp neg =", "1." },            { "1 exp 1 2 3 4 5", "1.e+1234" },  { "1 exp neg 1 2 3 4 5 6", "1.e-1234" },
    { "1 exp 0 0 7", "1.e+7" },         { "1 exp neg 0 7", "1.e-7" },       { "1 exp exp 7", "1.e+7" },
    { "1 exp 7 exp 8", "1.e+78" },      { "1 exp . 7", "1.e+7" },           { "1 exp 7 . 8", "1.e+78" },
    { "1 exp 1 2 back", "1.e+1" },      { "1 exp 1 2 neg back", "1.e-1" },  { "1 exp 1 2 neg back back", "1.e+0" },
    { "1 exp 5 back back", "1." },      { "1 exp 5 back back 7", "1.7" },   { "1 exp 5 back back back 7", "17." },     // it has added the point
    { "1.2 exp back 5", "1.25" },       { "1 exp neg back exp 5", "1.e+5" },
    { "1 neg exp 5 neg", "-1.e-5" },    { "1 exp 5 back 6", "1.e+6" },      { "1 exp 9 9 9 9 * 10 =", "Error" },
    { "1 exp 9 9 9 9 neg =", "1.e-9999" },
    // at the beginning it belongs to a 0
    { "exp", "0.e+0" },                 { "exp 5", "0.e+5" },               { "exp neg 5 =", "0." },
    { "5 c exp 3", "0.e+3" },           { "5 ce exp 3", "0.e+3" },          { "5 back exp 3", "0.e+3" },
    { "0 exp 3", "0.e+3" },             { "exp back back 7", "7." },
    // only a number that is being typed has one
    { "9 sqrt exp 2", "2." },           { "2 + 3 = exp 4", "4." },          { "5 + exp 3", "3." },
    { "0 + exp 3", "3." },              { "5 - 5 = exp 3", "3." },          { "7 ms c mr exp 3", "3." },
    { "pi exp 4", "4." },               { "9 sqrt exp", "3." },             { "5 + exp", "5." },
    // a result that looks like the first digit
    { "9 sqrt 3 5", "35." },            { "2 int 2 8", "28." },             { "cos 1 2", "12." },
    { "1 x^2 1 . 5", "1.5" },           { "4 sqrt 2 exp 3", "2.e+3" },      { "9 sqrt neg neg 3 5", "35." },
    { "9 sqrt 3 back", "0." },          { "9 sqrt 3 neg", "-3." },          { "9 sqrt 3 5 + 1 =", "36." },
    { "0 x^2 0 . 5", "0.5" },           { "0 x^2 0 5", "5." },              { "2 + 9 sqrt 3 5 =", "37." },
    { "hex A not not A B", "AB" },      { "bin 1 x^2 1 0 1", "101" },       { "oct 7 not not 7 7", "77" },
    // the other ways to a new number
    { "2 + 3 = 5 7", "57." },           { "( 2 + 3 ) 5 7", "57." },         { "7 ms c mr 7 1", "71." },
    { "3 dat 3 4", "34." },             { "3 dat sum 3 4", "34." },         { "1 + 1 2", "12." },
    { "12 ms 3", "3." },                { "12 m+ 3", "3." },                { "12 mc 3", "3." },
    { "12 rad 3", "3." },               { "12 deg 3", "3." },               { "12 grad 3", "3." },
    { "12 hex 3", "3" },                { "12 dec 3", "3." },               { "hex 1 2 hex 3", "3" },
    { "hex 1 2 qword 3", "3" },         { "12 ) 3", "3." },                 { "12 fe 3", "3." },
    { "12 fe fe 3", "3." },             { "12 inv 3", "3." },               { "12 hyp 3", "3." },
    // these end the typing, so there is nothing to delete
    { "12 mc back", "12." },            { "12 ms back", "12." },            { "12 rad back", "12." },
    { "1.50 mc", "1.5" },               { "0.0 rad", "0." },                { "1 exp 3 mc", "1000." },
    { "12 inv back", "12." },            { "3 + 5 ce mc 2 =", "5." },        { "3 + 12 rad =", "15." },
    // 0 has no sign, 0.5 may get one before its digits
    { "0 neg", "0." },                  { "0 neg 5", "5." },                { "fe neg", "0.e+0" },
    { "5 - 5 = neg", "0." },            { "0 . neg 5", "-0.5" },            { "0.5 neg back", "-0." },
    { "0.5 neg back back", "0." },      { "5 neg back", "0." },             { "5 neg back 6", "6." },
    // digits
    { "0 0 0 7", "7." },                { "0 . 0 0 7", "0.007" },           { ". 7", "0.7" },
    { "1 . 2 . 3", "1.23" },            { "1 . . 2", "1.2" },               { "0 . back 7", "7." },
    { "12345678901234567890123456789012", "12345678901234567890123456789012." },
    { "123456789012345678901234567890123", "12345678901234567890123456789012." },
    { "0.00012345678901234567890123456789", "0.00012345678901234567890123456789" },     // with the zeros after the point
    { "0.000123456789012345678901234567899", "0.00012345678901234567890123456789" },
    { "0.12345678901234567890123456789012 neg 9", "-0.12345678901234567890123456789012" },
    { "1.2345678901234567890123456789012 3", "1.2345678901234567890123456789012" },
    { "12345678901234567890123456789012 . 5", "12345678901234567890123456789012." },
    { "12345678901234567890123456789012 . back", "12345678901234567890123456789012." },                 // the point has been typed
    { "1234567890123456789012345678901 neg 2", "-12345678901234567890123456789012." },                  // the sign is not a digit
    { "0.1234567890123456789012345678901 neg 2", "-0.12345678901234567890123456789012" },
    { "12345678901234567890123456789012 exp 5", "12345678901234567890123456789012.e+5" },
    { "1 exp 31 = 1 2", "12." },
};

TEST_CASE("typing a number")
{
    for (const auto &t : typed) DYNAMIC_SECTION(t.keys) CHECK(run(I, t.keys) == t.display);
}

// Whatever is on the display, a new number is typed as after C
TEST_CASE("a new number does not depend on the old one")
{
    static const std::string before[] = {
        "%s sqrt sqrt x^2 x^2", "%s int", "%s neg neg int", "%s x^2 inv x^2", "%s 1/x 1/x", "%s + 0 =", "%s =", "0 + %s = =", "( %s )", "( 1 * %s )",
        "%s ms c mr", "%s ms", "%s m+", "%s mc", "%s dat c ave", "%s dat", "%s rad", "%s grad", "%s deg", "%s dec", "%s )", "%s +", "%s * 1 +", "%s x^y",
        "1 + %s int", "1 + ( %s int", "1 + ( %s )", "%s fe fe", "%s hex dec", "%s not not", "@3 @3 %s int" };
    static const std::string after[] = { "%s", "%s 5", "%s %s %s", "%s . 5", "0 %s", ". %s", "%s 7 back", "%s 7 neg", "%s back 6", "%s exp 3", "%s exp neg 3 back" };
    auto fill = [](std::string s, const std::string &digit) {
        for (size_t i; (i = s.find("%s")) != std::string::npos; ) s.replace(i, 2, digit);
        return s;
    };
    int wrong = 0, compared = 0;
    for (const std::string mode : { "", "hex ", "oct ", "bin " }) for (char digit : std::string("0123456789ABCDEF")) {
        const std::string d(1, digit);
        if (digit >= (mode == "hex " ? 'G' : mode == "oct " ? '8' : mode == "bin " ? '2' : ':')) continue;
        for (const std::string &b : before) for (const std::string &a : after) {
            const std::string first = fill(b, d), number = fill(a, d);
            run(I, mode);
            if (!press(first) || !core_enabled(keyId(d)) || std::string(core_display()) == "Error") continue;
            compared++;
            const std::string want = run(I, mode + first + " c " + number), got = run(I, mode + first + " " + number);
            if (got != want && wrong++ < 10) FAIL_CHECK(mode << first << " " << number << ": " << got << ", after C " << want);
        }
    }
    CHECK(wrong == 0);
    CHECK(compared > 8000);
}

// ---------- a model of typing: the rules of the Windows calculator, see CalcInput.cpp in its source ----------

struct Typing {
    std::string number, exponent;
    bool minus, exponentMinus, hasExponent, on;
    int base;

    void clear() { number = exponent = ""; minus = exponentMinus = hasExponent = false; on = true; }
    size_t digits() const { return number.size() - (number.find('.') != std::string::npos) - (number[0] == '0'); }

    void key(const std::string &k)
    {
        const bool digit = std::isxdigit((unsigned char)k[0]) && k.size() == 1;
        if (!on) {
            if (k == "neg" || k == "back" || k == "exp") return;        // of the result
            clear();
        }
        if (digit && hasExponent) {
            if (exponent == "0") exponent = "";
            if (exponent.size() < 4) exponent += k;
        } else if (digit && base != 10) {
            if ((!number.empty() || k != "0") && std::strtoull(number.c_str(), nullptr, base) <= ~0ULL / base) number += k;
        } else if (digit) {
            if ((!number.empty() || k != "0") && (number.empty() || digits() < 32)) number += k;
        } else if (k == ".") {
            if (base == 10 && !hasExponent && number.find('.') == std::string::npos) number += number.empty() ? "0." : ".";
        } else if (k == "exp") {
            if (base != 10 || hasExponent) return;
            key(".");
            hasExponent = true;
            exponentMinus = false;
        } else if (k == "neg") {
            if (hasExponent) exponentMinus = !exponentMinus;
            else if (!number.empty()) minus = !minus;
        } else if (k == "back") {
            if (hasExponent) {
                if (exponent.empty() || exponent == "0") { hasExponent = false; exponent = ""; return; }
                exponent.pop_back();
                if (exponent.empty()) exponentMinus = false;
                return;
            }
            if (!number.empty()) number.pop_back();
            if (number == "0") number = "";
            if (number.empty()) minus = false;
        }
    }
    std::string display() const
    {
        std::string s = (minus ? "-" : "") + (number.empty() ? "0" : number);
        if (base == 10 && s.find('.') == std::string::npos) s += ".";
        return hasExponent ? s + (exponentMinus ? "e-" : "e+") + (exponent.empty() ? "0" : exponent) : s;
    }
};

TEST_CASE("typing against the model")
{
    const int layout = GENERATE(int(LAYOUT_SCIENTIFIC), int(LAYOUT_RPN)), rounds = layout == LAYOUT_RPN ? 1500 : 5000;
    CAPTURE(layout);
    static const std::vector<std::string> decimal = { "0", "0", "1", "2", "3", "5", "7", "9", ".", ".", "exp", "exp", "neg", "neg", "back", "back", "back" },
        integer = { "0", "0", "1", "1", "2", "7", "8", "A", "F", "F", "back", "back" },
        others = { "+", "-", "*", "=", "int", "1/x", "x^2", "(", ")", "ms", "mr", "m+", "mc", "deg", "rad", "grad", "sum", "dat", "@0", "@5", "not", "dec", "hex", "oct",
                   "bin", "qword" };
    std::mt19937 random(1);
    auto pick = [&random](const std::vector<std::string> &from) { return from[random() % from.size()]; };
    int wrong = 0, compared = 0;
    for (int n = 0; n < rounds; n++) {
        run(layout, "");
        Typing t;
        t.base = 10;
        t.clear();
        std::string keys;
        for (int i = 0; i < 30; i++) {
            std::string k = random() % 8 ? pick(t.base == 10 ? decimal : integer) : random() % 6 ? pick(others) : random() % 2 ? "c" : "ce";
            if (!core_enabled(keyId(k)) || !core_visible(keyId(k))) continue;
            if (layout == LAYOUT_RPN && (k == "(" || k == ")")) k = k == "(" ? "swap" : "drop";
            keys += " " + k;
            const std::string old = core_display();
            core_press(keyId(k));
            const std::string shown = core_display();
            if (shown == "Error") break;
            if (k == "c" || k == "ce")
                t.clear();
            else if (std::find(others.begin(), others.end(), k) != others.end() || k == "swap" || k == "drop") {        // not a part of a number
                // these only end the typing
                double a, b;
                if (t.on && (k == "ms" || k == "m+" || k == "mc" || k == "deg" || k == "rad" || k == "grad" || k == "dat") && t.base == 10)
                    if (!toDouble(old, &a) || !toDouble(shown, &b) || std::fabs(a - b) > 1e-14 * std::fabs(a))
                        if (wrong++ < 10) FAIL_CHECK(keys << ": " << old << " has become " << shown);
                t.on = false;
                t.base = core_checked(IDC_RADIO_HEX) ? 16 : core_checked(IDC_RADIO_OCT) ? 8 : core_checked(IDC_RADIO_BIN) ? 2 : 10;
                continue;
            } else {
                const bool was = t.on;
                if (!was && k == "exp" && shown != old) t.clear();      // after any 0
                t.key(k);
                if (!was && !t.on) continue;                    // the sign of a result, or nothing
            }
            compared++;
            if (shown != t.display()) {
                if (wrong++ < 10) FAIL_CHECK(keys << ": " << shown << ", must be " << t.display());
                break;
            }
        }
    }
    CHECK(wrong == 0);
    CHECK(compared > 10 * rounds);
}

// The next operator, "=" or "(" must work as if the useless key had not been pressed
TEST_CASE("a key that does nothing leaves no trace")
{
    static const struct { const char *before, *keys; } useless[] = {
        { "5 +", ")" }, { "5 + 3 *", ")" }, { "5 -", "exp" }, { "2 + 3 =", ")" }, { "2 + 3 =", "exp" }, { "2 + 3 =", "back" }, { "9 sqrt", ")" }, { "9 sqrt", "exp" },
        { "9 sqrt", "back" }, { "2 + 9 sqrt", ")" }, { "( 2 + 3 )", ")" }, { "( 2 + 3 )", "exp" }, { "( 2 + 3 )", "back" }, { "2 * ( 3 + 4 )", ")" }, { "5 +", "back" },
        { "5 +", "A" }, { "", ")" }, { "", "back" }, { "", "neg" }, { "1.5", "." }, { "1 exp 3", "exp" }, { "1 exp 3", "." },
        { "1 / 0 =", "7" }, { "1 / 0 =", "+" }, { "1 / 0 =", ")" }, { "1 / 0 =", "exp" }, { "1 / 0 =", "back" }, { "1 / 0 =", "neg" }, { "1 / 0 =", "mr" },
        { "1 / 0 =", "=" }, { "1 / 0 =", "(" }, { "1 / 0 =", "sin" }, { "1 / 0 =", "%" }, { "1 / 0 =", "@3" }, { "5 - 5 =", "neg" }, { "2 + 3 =", "7 ms mr" },
        { "hex 5 +", "." }, { "oct 5 +", "9" }, { "hex byte 1 2", "3" }, { "12345678901234567890123456789012", "3" } };
    static const char *after[] = { "", "=", "= =", "- 2 =", "* 2 =", "( 4 ) =", ") =", "neg =", "sqrt", "x^2 =", "3 =", "ms c mr", "back 3 =", "c 5 =" };
    for (const auto &u : useless) for (const std::string a : after) {
        if (std::string(u.keys) == "7 ms mr") continue;
        const std::string want = run(I, std::string(u.before) + " " + a), text = line(), parens = core_paren();
        CAPTURE(u.before, u.keys, a);
        CHECK(run(I, std::string(u.before) + " " + u.keys + " " + a) == want);
        CHECK(line() == text);
        CHECK(core_paren() == parens);
    }
}

// The number without the separator that no digit follows
TEST_CASE("copying")
{
    static const struct { const char *keys, *text; } table[] = {
        { "", "0" },          { "5", "5" },             { "5 .", "5" },          { "5 . 0", "5.0" },   { "0 . 5", "0.5" },    { "1 / 0 =", "Error" },
        { "1 exp 5", "1.e+5" }, { "fe", "0.e+0" },      { "fe ce", "0" },    { "fe 7 =", "7.e+0" }, { "7 neg", "-7" },     { "hex F F", "FF" },
        { "hex", "0" },       { "2 x^y 200 =", "1.6069380442589902755419620923412e+60" }, { "7 ce", "0" }, { "7 back", "0" } };
    for (const auto &t : table) DYNAMIC_SECTION(t.keys) { run(I, t.keys); CHECK(copied() == t.text); }
    run(S, "1234567 .");
    core_set_locale(",", "\xC2\xA0");
    core_set_grouping(1);
    CHECK(copied() == "1\xC2\xA0" "234\xC2\xA0" "567");
}

// ---------- pasting ----------

static const struct { const char *text, *display, *line; } pasted[] = {
    { "5", "5.", "5" },                     { "0", "0.", "" },                      { "007", "7.", "7" },
    { "3.14", "3.14", "3.14" },             { "3,14", "3.14", "3.14" },             { ".5", "0.5", "0.5" },
    { "5.", "5.", "5" },                    { "00.50", "0.50", "0.50" },            { "0.0", "0.0", "0.0" },
    // the sign
    { "-5", "-5.", "-5" },                  { "+5", "5.", "5" },                    { "-.5", "-0.5", "-0.5" },
    { "- 5", "-5.", "-5" },                 { "-0", "0.", "" },                     { "-0e5", "0.e+5", "0e+5" },
    { "\xE2\x88\x92" "5", "-5.", "-5" },     // U+2212
    { "\xE2\x80\x93" "5", "-5.", "-5" },
    { "3*-2=", "-6.", "3 * (-2) =" },       { "3*(-2)=", "-6.", "3 * (-2) =" },     { "2--3=", "5.", "2 - (-3) =" },
    { "2-3=", "-1.", "2 - 3 =" },           { "(2)-3=", "-1.", "(2) - 3 =" },       { "-(2+3)=", "-5.", "-(2 + 3) =" },
    { "2+3=-1=", "4.", "5 - 1 =" },         { "5!-20=", "100.", "fact(5) - 20 =" }, { "3*+2=", "6.", "3 * 2 =" },
    // the exponent
    { "1.5e+20", "1.5e+20", "1.5e+20" },    { "1.5e-7", "1.5e-7", "1.5e-7" },       { "-1.5E-7", "-1.5e-7", "-1.5e-7" },
    { "1e5", "1.e+5", "1e+5" },             { "1.e+50", "1.e+50", "1e+50" },        { "2e3*2=", "4000.", "2e+3 * 2 =" },
    { "3e-2-1=", "-0.97", "3e-2 - 1 =" },   { "1e0005", "1.e+5", "1e+5" },          { "1e9999", "1.e+9999", "1e+9999" },
    { "1.5e\xE2\x88\x92" "7", "1.5e-7", "1.5e-7" },
    { "1e10000", "Error", "" },             { "1e99999999999999999999", "Error", "" },  { "1e-99999999999999999999", "0.", "" },
    { "12e", "12.", "12" },                 { "12e+3", "12.e+3", "12e+3" },         { "12e+", "12.", "12 +" },
    // separators of thousands
    { "1,234.5", "1234.5", "1234.5" },      { "1.234,5", "1234.5", "1234.5" },      { "1,234,567", "1234567.", "1234567" },
    { "1.234.567", "1234567.", "1234567" }, { "1,234,567.89", "1234567.89", "1234567.89" }, { "12,34,567.8", "1234567.8", "1234567.8" },
    { "123,456", "123456.", "123456" },     { "12,345,678", "12345678.", "12345678" },      { "123.456.789", "123456789.", "123456789" },
    { "1,234", "1234.", "1234" },           { "-1,234", "-1234.", "-1234" },        { "0,123", "0.123", "0.123" },
    { "1.234", "1.234", "1.234" },          { "1234,567", "1234.567", "1234.567" }, { "12,34", "12.34", "12.34" },
    { "1,2345", "1.2345", "1.2345" },       { ",234", "0.234", "0.234" },           { "28.12.2026", "28.122026", "28.122026" },
    { "1 234 567,89", "1234567.89", "1234567.89" }, { "1\xC2\xA0" "234,5", "1234.5", "1234.5" }, { "1\xE2\x80\xAF" "234", "1234.", "1234" },
    { "1\xE2\x80\x89" "234", "1234.", "1234" },
    // more than one can type: with all the digits
    { "12345678901234567890123456789012345678", "1.2345678901234567890123456789012e+37", "1.2345678901234567890123456789012e+37" },
    { "3.14159265358979323846264338327950288419716939937510", "3.1415926535897932384626433832795", "3.1415926535897932384626433832795" },
    { "4@12345678901234567890123456789012345678", "1.2345678901234567890123456789012e+37", "1.2345678901234567890123456789012e+37" },
    { "4@1e99999", "Error", "" },           { "4@1e-9999999", "0.", "" },
    // the keyboard
    { "2+3", "3.", "2 + 3" },               { "2 + 3 =", "5.", "2 + 3 =" },         { "2+3=\r\n", "5.", "2 + 3 =" },
    { "(2+3)*4,5=", "22.5", "(2 + 3) * 4.5 =" }, { "2\xC3\x97" "3=", "6.", "2 * 3 =" }, { "6\xC3\xB7" "4=", "1.5", "6 / 4 =" },
    { "5!", "120.", "fact(5)" },            { "7 % 4 =", "3.", "7 Mod 4 =" },       { "6^3=", "5.", "6 Xor 3 =" },
    { "9;", "9.", "int(9)" },               { "2y10=", "1024.", "2 ^ 10 =" },       { "30s", "0.5", "sin(30)" },
    { "6|1=", "7.", "6 Or 1 =" },           { "5~", "-6.", "not(5)" },              { "5+$*3=", "15.", "5 * 3 =" },
    // what has no button is skipped
    { "abc", "0.", "" },                    { "\xD0\xBF\xD1\x80", "0.", "" },    { "$5", "5.", "5" },
    { "5 \xE2\x82\xBD", "5.", "5" },     { "\\", "0.", "" },                    { "2+a3=", "5.", "2 + 3 =" },
    // the sequences of XP
    { "7:m 3:p :r", "10.", "10" },          { "7:m :c :r", "0.", "" },              { "5+3:q", "0.", "" },
    { "7:M5+:R=", "12.", "5 + 7 =" },       { ":", "0.", "" },                      { ":z5", "5.", "5" },
    { "2:e5", "2.e+5", "2e+5" },            { "2:E-5+1=", "1.00002", "2e-5 + 1 =" }, { "2x5", "2.e+5", "2e+5" },     // X is the key of Exp
    { "2x", "2.e+0", "2e+0" },              { "Итого: 1 234,50", "1234.50", "1234.50" },     // a colon takes no digit
    // nothing goes on after an error
    { "1/0", "0.", "1 / 0" },               { "1/0=5", "Error", "1 / 0 =" },        { "1/0=5+3=", "Error", "1 / 0 =" },
    { "0r-5", "Error", "1/(0)" },           { "(1/0)7", "Error", "(1 / 0)" },       { "1/0=:q7", "7.", "7" },
};

TEST_CASE("pasting")
{
    for (const auto &p : pasted) DYNAMIC_SECTION(p.text) {
        run(I, "7 1");
        paste(p.text);
        CHECK(std::string(core_display()) == p.display);
        CHECK(line() == p.line);
    }
    SECTION("nothing") {
        run(I, "7 1");
        for (const char *nothing : { "", " ", " \t\r\n\v\f\xC2\xA0" }) paste(nothing);
        CHECK(std::string(core_display()) == "71.");
    }
    SECTION("the digits of the current base") {
        static const struct { const char *mode, *text, *display; } integers[] = {
            { "hex", "FF", "FF" },       { "hex", "ff", "FF" },          { "hex", "DEAD BEEF", "DEADBEEF" }, { "hex", "0x1F", "1F" },
            { "hex", "1.5", "15" },      { "hex", "1E5", "1E5" },        { "hex", "E", "E" },                { "hex", "A+1=", "B" },
            { "hex", "-1=", "FFFFFFFFFFFFFFFF" },                        { "bin", "1111 0000", "11110000" }, { "bin", "102", "10" },
            { "oct", "789", "7" },       { "hex byte", "1FF", "1F" },    { "oct", "1777777777777777777777", "1777777777777777777777" },
            { "hex", "123456789ABCDEF01", "123456789ABCDEF0" },          { "hex", "2:e5", "2E5" } };
        for (const auto &i : integers) {
            CAPTURE(i.mode, i.text);
            run(I, i.mode);
            paste(i.text);
            CHECK(std::string(core_display()) == i.display);
        }
    }
    SECTION("another system") {
        static const struct { const char *decimal, *group, *text, *display; } systems[] = {
            { ",", "\xC2\xA0", "1.234", "1,234" },      { ",", "\xC2\xA0", "1,234", "1,234" },   { ",", "\xC2\xA0", "1.234.567,8", "1234567,8" },
            { ",", ".", "1.234", "1234," },              { ",", ".", "1,234", "1,234" },           { ",", ".", "0.234", "0,234" },
            { ".", "\xE2\x80\x99", "1\xE2\x80\x99" "234.5", "1234.5" },                       { ".", "", "1,234", "1.234" },
            { "\xD9\xAB", "\xD9\xAC", "1\xD9\xAC" "234\xD9\xAB" "5", "1234\xD9\xAB" "5" } };
        for (const auto &s : systems) {
            CAPTURE(s.decimal, s.group, s.text);
            run(I, "");
            core_set_locale(s.decimal, s.group);
            paste(s.text);
            CHECK(std::string(core_display()) == s.display);
        }
    }
    SECTION("into a calculation") {
        run(I, "7 *");
        paste("-5");
        press("=");
        CHECK(std::string(core_display()) == "-35.");
        CHECK(line() == "7 * (-5) =");
        run(I, "2 * 3");
        paste("1e2");
        press("=");
        CHECK(std::string(core_display()) == "200.");
        run(I, "2 + 3 =");
        paste("4+1");
        press("=");
        CHECK(line() == "4 + 1 =");
        run(I, "1 / 0 =");
        paste("-5");
        CHECK(std::string(core_display()) == "-5.");
    }
    SECTION("the number can be edited") {
        static const struct { const char *text, *keys, *display; } edits[] = {
            { "12.5", "back", "12." },  { "12.5", "7", "12.57" },   { "-5", "neg", "5." },     { "-5", "back", "0." },    { "1e5", "back 7", "1.e+7" },
            { "1e5", "neg", "1.e-5" },  { "1e5", "back back 2", "1.2" }, { "1.5e-7", "3", "1.5e-73" }, { "0", "7", "7." },  { "12", "exp 3", "12.e+3" },
            { "12345678901234567890123456789012345678", "back", "1.2345678901234567890123456789012e+37" }, { "12345678901234567890123456789012345678", "7", "7." },
            { "12345678901234567890123456789012", "back", "1234567890123456789012345678901." }, { "1e1234", "back", "1.e+123" } };
        for (const auto &e : edits) {
            CAPTURE(e.text, e.keys);
            run(I, "");
            paste(e.text);
            press(e.keys);
            CHECK(std::string(core_display()) == e.display);
        }
    }
    SECTION("very long") {
        run(I, "");
        paste(std::string(200, '9'));
        CHECK(std::string(core_display()) == "1.e+200");
        for (int n = 250; n < 260; n++) {
            paste(std::string(size_t(n), '9'));
            CHECK(core_display() == (n < 256 ? "1.e+" + std::to_string(n) : "0."));
        }
        run(I, "7 1");
        paste(std::string(5000, '9'));                          // it does not fit: nothing is better than another number
        CHECK(std::string(core_display()) == "0.");
        paste("0." + std::string(5000, '3'));
        CHECK(std::string(core_display()) == "0.");
        paste(std::string(5000, '(') + std::string(5000, ')'));
        CHECK(std::string(core_display()) == "0.");
        paste("0" + [] { std::string sum; for (int n = 1; n <= 20000; n++) sum += "+" + std::to_string(n); return sum; }() + "=");
        CHECK(std::string(core_display()) == "200010000.");
        CHECK(core_history_count() == 1);
    }
    SECTION("a log, a book or a table by mistake must not stop the calculator") {
        // these took minutes: every key costs more with thousands of parentheses or a number of nearly 1e-9999
        for (const std::string part : { "(", "7/" }) {
            run(I, "2 + ( 3");
            std::string text;
            while (text.size() < 200000) text += part;
            const std::clock_t start = std::clock();
            paste(text);
            CAPTURE(part);
            CHECK(double(std::clock() - start) / CLOCKS_PER_SEC < 6);
            CHECK(std::string(core_display()) == "Error");
            CHECK(std::string(core_paren()) == "");
            press("c 2 + 3 =");
            CHECK(std::string(core_display()) == "5.");
        }
        for (const std::string part : { "1+", "1-2*3+", "2*3=", "(9)", "-", ")", "5.5 ", "\xD0\xBF" }) {
            std::string text;
            while (text.size() < 50000) text += part;
            const std::clock_t start = std::clock();
            paste(text);
            CAPTURE(part);
            CHECK(double(std::clock() - start) / CLOCKS_PER_SEC < 3);
        }
        const std::clock_t start = std::clock();
        paste(std::string(1000000, ' ') + "5");                 // it was 8 seconds
        CHECK(std::string(core_display()) == "5.");
        CHECK(double(std::clock() - start) / CLOCKS_PER_SEC < 4);
    }
}

// "12.5*-3e2@=" does the same as the keys, whatever comes after what
TEST_CASE("pasting is typing")
{
    static const struct { const char *text, *keys; bool operand; } signs[] = {       // operand: a number with a sign may follow
        { "+", "+", true },     { "-", "-", true },     { "*", "*", true },     { "/", "/", true },     { "(", "(", true },     { "(", "(", true },
        { "%", "mod", true },   { "y", "x^y", true },   { "&", "and", true },   { "|", "or", true },    { "^", "xor", true },   { "<", "lsh", true },
        { ")", ")", false },    { ")", ")", false },    { "=", "=", false },    { "=", "=", false },    { "@", "x^2", false },  { "#", "x^3", false },
        { "!", "n!", false },   { "r", "1/x", false },  { ";", "int", false },  { "l", "log", false },  { "n", "ln", false },   { "s", "sin", false },
        { "it", "inv tan", false }, { "p", "pi", false }, { "v", "fe", false }, { "~", "not", false },  { ":m", "ms", false },  { ":R", "mr", false },
        { ":p", "m+", false },  { ":c", "mc", false },  { ":q", "c", false },   { "\\", "dat", false } };
    static const std::string before[] = {
        "", "", "", "5", "5 +", "2 + 3", "2 + 3 =", "5 - 5 =", "( 2", "2 * ( 3 +", "( 2 + 3 )", "1 exp 3", "1 exp", "9 inv x^2", "0 . 5", "1 / 0 =", "( ( 0 ln", "7 ms", "200 + 10 mod",
        "fe 5", "7 dat", "inv", "hyp", "rad", "0", "mr", "2 x^y" };
    std::mt19937 random(1);
    auto state = [] { return std::string(core_display()) + "|" + line() + "|" + core_paren() + "|" + core_memory() + "|" + std::to_string(calc_stat_count()); };
    int wrong = 0, errors = 0, numbers = 0;
    for (int i = 0; i < 5000; i++) {
        std::string text, keys;
        bool operand = true, number = false, sign = false;                          // sign: "-" that must not become a part of a number
        for (int n = 2 + int(random() % 12); n > 0; n--) {
            if (!number && !sign && random() % 2) {
                const std::string whole = std::to_string(random() % (random() % 3 ? 100 : 3)), fraction = random() % 3 ? "" : "." + std::to_string(random() % 90 + 10),
                                  power = std::to_string(random() % 20 + 1);
                const bool minus = operand && random() % 3 == 0, exponent = random() % 5 == 0, down = random() % 2;
                text += (minus ? "-" : "") + whole + fraction + (exponent ? (down ? "e-" : random() % 2 ? "e+" : "E") + power : "");
                keys += " " + whole + fraction + (minus ? " neg" : "") + (exponent ? " exp " + power + (down ? " neg" : "") : "");
                number = true;
                operand = false;
                numbers++;
                continue;
            }
            const auto &s = signs[random() % (sizeof(signs) / sizeof(signs[0]))];
            sign = operand && (*s.text == '+' || *s.text == '-');
            text += s.text;
            keys += std::string(" ") + s.keys;
            operand = s.operand;
            number = false;
        }
        const std::string &first = before[random() % (sizeof(before) / sizeof(before[0]))];
        run(I, first + " ce" + keys);
        const std::string want = state();
        run(I, first);
        paste(text);
        errors += want.compare(0, 5, "Error") == 0;
        if (state() != want && wrong++ < 10) FAIL_CHECK(first << " and " << text << ": " << state() << ", typed" << keys << ": " << want);
    }
    CHECK(wrong == 0);
    CHECK(errors > 500);
    CHECK(numbers > 10000);
}

// In reverse Polish notation the number on the display goes up, as before a typed one; "=" is Enter, and the other keys are those of the page
TEST_CASE("pasting is typing, in reverse Polish notation")
{
    static const struct { const char *text, *keys; } signs[] = {
        { "+", "+" }, { "-", "-" }, { "*", "*" }, { "/", "/" }, { "=", "enter" }, { "=", "enter" }, { "(", "swap" }, { ")", "drop" }, { "%", "%" }, { "y", "x^y" },
        { "@", "x^2" }, { "r", "1/x" }, { ";", "int" }, { "p", "pi" }, { ":m", "ms" }, { ":R", "mr" }, { ":p", "m+" }, { ":q", "c" }, { "it", "inv tan" } };
    static const std::string before[] = { "", "5", "5 enter", "2 enter 3 +", "9 inv x^2 5", "fe 5", "7 enter 5", "1 exp 3", "9 inv x^2", "0 . 5", "0", "5 ce", "1 2 back", "7 ms", "mr", "inv", "hyp",
        "200 enter 10 %", "3 enter 1 enter 0 /", "2 enter 0 ln" };
    std::mt19937 random(1);
    auto state = [] { return std::string(core_stack(2)) + "|" + core_stack(1) + "|" + core_stack(0) + "|" + core_display() + "|" + core_memory() + "|" + std::to_string(core_history_count()); };
    int wrong = 0;
    for (int i = 0; i < 2500; i++) {
        std::string text, keys;
        bool number = false;
        for (int n = 1 + int(random() % 10); n > 0; n--) {
            if (!number && random() % 2 && (text.empty() || !std::strchr("+-", text.back()))) {         // that would be its sign
                const std::string digits = std::to_string(random() % 100) + (random() % 3 ? "" : "." + std::to_string(random() % 90 + 10));
                text += digits;
                keys += " " + digits;
                number = true;
                continue;
            }
            const auto &s = signs[random() % (sizeof(signs) / sizeof(signs[0]))];
            text += s.text;
            keys += std::string(" ") + s.keys;
            number = false;
        }
        const std::string &first = before[random() % (sizeof(before) / sizeof(before[0]))];
        const bool error = run(LAYOUT_RPN, first) == "Error";
        press((error ? "ce" : "inv inv") + keys);                           // Inv twice only ends the typing
        const std::string want = state();
        run(LAYOUT_RPN, first);
        core_paste(text.c_str(), [](int idc, void *) { return int(idc != IDC_BUTTON_SQRT && idc != IDC_BUTTON_LEFTPAR && idc != IDC_BUTTON_RIGHTPAR); }, nullptr);
        if (state() != want && wrong++ < 10) FAIL_CHECK(first << " and " << text << ": " << state() << ", typed" << keys << ": " << want);
    }
    CHECK(wrong == 0);
}

// What was copied comes back, whatever the system, the base and the form of the number are
TEST_CASE("copy and paste")
{
    static const struct { const char *decimal, *group; } systems[] = { { ".", "," }, { ",", "\xC2\xA0" }, { ",", "." }, { ".", "\xE2\x80\x99" }, { ",", "\xE2\x80\xAF" },
        { "\xD9\xAB", "\xD9\xAC" }, { ".", "\xE2\xB9\x81" } };             // Swiss, French, Arabic, Adlam
    static const std::string numbers[] = {
        "0", "7", "12", "123", "1234", "12345", "1234567", "1234.5", "123.456", "0.5", "0.001", "0.001234", "1 / 3 =", "2 / 3 0 0 0 =", "1 / 3 exp 40 =", "2 x^y 100 =",
        "2 x^y 200 =", "100 n!", "1 exp 9 9 9 9 =", "1 exp 9 9 9 9 neg =", "pi", "2 sqrt", "999999.999999", "1000", "1000000", "1.5 exp 20 =", "1 exp 31 =", "1 exp 32 =",
        "12345678901234567890123456789012", "0.00012345678901234567890123456789012", "1 / 7 exp 5 =", "123 / 1 exp 34 =" };
    int wrong = 0;
    for (const auto &system : systems) for (const std::string mode : { "", "fe ", "hex ", "oct ", "bin " }) for (int grouping : { 0, 1 })
        for (const std::string &number : numbers) for (const std::string sign : { "", " neg" }) {
            if (&system != systems && mode != "" && mode != "fe ") continue;            // the system does not matter there
            run(I, number + sign + " " + mode);
            core_set_locale(system.decimal, system.group);
            core_set_grouping(grouping);
            const std::string shown = core_display(), text = copied();
            if (shown == "Error") continue;
            press("c 1 +" + std::string(mode == "fe " ? " fe" : ""));
            paste(text);
            if (core_display() != shown && copied() != text && wrong++ < 10) FAIL_CHECK(mode << number << sign << ": " << shown << ", pasted " << core_display());
            press("=");                                         // it is a number, not a part of a calculation
            if (core_history_count() && std::string(core_history_expression(0)).compare(0, 4, "1 + ") && wrong++ < 10) FAIL_CHECK(number << sign << ": " << core_history_expression(0));
        }
    CHECK(wrong == 0);
}
