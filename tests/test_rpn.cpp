// The scientific mode in reverse Polish notation, by its keys. The stack alone is in test_stack
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
void start()
{
    prepare();
    core_set_layout(LAYOUT_RPN);
}

void press(const std::string &keys) { for (const std::string &k : splitKeys(keys)) core_press(keyId(k)); }

// From the top: "T Z Y X"
std::string all()
{
    char x[1100];
    core_copy_text(x, sizeof(x));
    return std::string(core_stack(2)) + " " + core_stack(1) + " " + core_stack(0) + " " + x;
}

std::string after(const std::string &keys)
{
    start();
    press(keys);
    return all();
}

// The newest first: "2 3 + = 5; 1 2 + = 3"
std::string history()
{
    std::string out;
    for (int i = 0; i < core_history_count(); i++)
        out += (i ? "; " : "") + std::string(core_history_expression(i)) + " = " + core_history_result(i);
    return out;
}

int everything(int, void *) { return 1; }
int onPage(int idc, void *) { return idc != IDC_BUTTON_LEFTPAR && idc != IDC_BUTTON_RIGHTPAR && idc != IDC_BUTTON_SQRT; }
}

TEST_CASE("typing, Enter and the operators")
{
    CHECK(after("") == "0 0 0 0");
    CHECK(after("2 enter 3 +") == "0 0 0 5");
    CHECK(after("12.5 enter 0.05 *") == "0 0 0 0.625");
    CHECK(after("2 enter 3 + 4 *") == "0 0 0 20");
    CHECK(after("2 enter 3 enter 4 * +") == "0 0 0 14");
    CHECK(after("05 enter 007") == "0 0 5 7");                  // a 0 is typed, too: the next digit belongs to the same number
    CHECK(after("5 enter 0") == "0 0 5 0");
    CHECK(after("5 enter . 5") == "0 0 5 0.5");
    CHECK(after("1 enter 3 / 3 *") == "0 0 0 1");
    CHECK(after("2 enter 10 x^y") == "0 0 0 1024");             // y^x
    CHECK(after("8 enter 3 inv x^y") == "0 0 0 2");
    CHECK(after("17 enter 5 mod") == "0 0 0 2");
    CHECK(after("200 enter 10 %") == "0 0 200 20");
    CHECK(after("200 enter 10 % +") == "0 0 0 220");
    CHECK(after("1 enter 2 swap") == "0 0 2 1");
    CHECK(after("1 enter 2 enter 3 drop") == "0 0 1 2");
    CHECK(after("1 enter 2 exp") == "0 0 1 2.e+0");
    core_convert(1, 0, 2);                                      // and no unit conversion
    CHECK(all() == "0 0 1 2.e+0");
    CHECK(after("2 enter ( 3 ) +") == "0 0 0 5");               // there are no such buttons here
}

TEST_CASE("correcting a number")
{
    CHECK(after("5 enter 12 back 3") == "0 0 5 13");
    CHECK(after("5 enter 1 back 3") == "0 0 5 3");              // all of it is deleted: the next one comes in its place
    CHECK(after("5 enter 12 ce 3") == "0 0 5 3");
    CHECK(after("5 enter ce 3") == "0 0 5 3");
    CHECK(after("5 enter 12 neg") == "0 0 5 -12");
    CHECK(after("5 enter 1 neg 2") == "0 0 5 -12");
    CHECK(after("5 enter neg 2") == "0 5 -5 2");
    CHECK(after("5 enter 1 exp 3") == "0 0 5 1.e+3");
    CHECK(after("5 enter 1 exp 3 neg enter") == "0 5 0.001 0.001");
    CHECK(after("1 enter 2 enter 3 c") == "0 0 0 0");
    CHECK(after("1 enter 2 enter 3 c 4") == "0 0 0 4");
}

TEST_CASE("numbers that are not typed go up, too")
{
    CHECK(after("7 ms 5 mr") == "0 7 5 7");
    CHECK(after("7 ms 5 enter mr") == "0 7 5 7");
    CHECK(after("5 pi drop") == "0 0 0 5");
    CHECK(after("9 inv x^2 4") == "0 0 3 4");                   // a result
    CHECK(after("1 enter 2 + 4") == "0 0 3 4");
    CHECK(after("0 inv inv 6") == "0 0 0 6");
    CHECK(after("5 enter 0 m+ 6") == "0 5 0 6");
    CHECK(after("5 inv inv 6") == "0 0 5 6");                   // the typing has ended

    start();
    press("5");
    core_constant("c", "299792458");
    CHECK(all() == "0 0 5 299792458");
    press("*");
    CHECK(history() == "5 c * = 1498962290");
    press("1 enter 1 +");
    core_history_load(1);
    CHECK(all() == "0 1498962290 2 1498962290");
    core_paste("1 234", onPage, nullptr);
    CHECK(all() == "1498962290 2 1498962290 1234");

    start();
    core_stat_open(1);
    press("2 dat 4 dat ave");
    CHECK(all() == "0 2 4 3");
    core_stat_load(0);
    CHECK(all() == "2 4 3 2");
}

TEST_CASE("an error leaves the numbers in their places")
{
    CHECK(after("1 enter 2 enter 3 enter 0 / ce") == "1 2 3 0");
    CHECK(after("1 enter 2 enter 3 enter 0 / ce 5 /") == "2 2 3 0");        // 0 / 5: 5 pushed the 0 up
    CHECK(after("1 enter 2 enter 3 enter 0 / 5 + enter swap drop ce") == "1 2 3 0");
    CHECK(after("1 enter 0 ln ce") == "0 0 1 0");
    CHECK(after("1 enter 0 / c") == "0 0 0 0");
    CHECK(after("4 enter 0 / hex") == "0 0 4 0");
    start();
    press("7 enter 0 /");
    CHECK(std::string(core_display()) == "Error");
    CHECK(std::string(core_stack(0)) == "7");                   // still in sight
    core_paste("5", onPage, nullptr);
    CHECK(all() == "0 7 0 5");
    CHECK(core_history_count() == 0);
}

TEST_CASE("the history has final results")
{
    start();
    press("2 enter 3 +");
    CHECK(history() == "2 3 + = 5");
    press("4 enter 5 -");
    CHECK(history() == "4 5 - = -1; 2 3 + = 5");
    press("*");
    CHECK(history() == "2 3 + 4 5 - * = -5");                   // both of them went into this one
    press("200 enter 10 %");
    CHECK(history() == "200 10 % = 20; 2 3 + 4 5 - * = -5");
    press("+");
    CHECK(history() == "200 10 % + = 220; 2 3 + 4 5 - * = -5");
    CHECK(core_history_rpn(0));

    start();
    press("9 inv x^2");
    CHECK(history() == "9 sqrt = 3");
    press("4 1/x *");
    CHECK(history() == "9 sqrt 4 1/x * = 0.75");
    press("neg");
    CHECK(history() == "9 sqrt 4 1/x * +/- = -0.75");
    press("c 30 sin 2 inv ln");
    CHECK(history().find("2 e^x = 7.38905609893065022723042746057") == 0);
    CHECK(history().find("; 30 sin = 0.5; ") != std::string::npos);

    start();
    press("2 enter 3 + ms");                                    // only kept in the memory
    press("c mr 1 +");
    CHECK(history() == "5 1 + = 6; 2 3 + = 5");
    core_history_clear();
    press("1 +");
    CHECK(history() == "5 1 + 1 + = 7");
}

TEST_CASE("a very long chain")
{
    start();
    press("1 enter");
    for (int i = 0; i < 1500; i++) press("1 +");
    CHECK(all() == "0 0 0 1501");
    CHECK(core_history_count() < 10);
    for (int i = 0; i < core_history_count(); i++) CHECK(std::string(core_history_expression(i)).size() < 1100);
    for (int i = 0; i < 300; i++) press("neg");
    CHECK(all() == "0 0 0 1501");
}

TEST_CASE("number bases")
{
    CHECK(after("255 enter hex") == "0 0 FF FF");
    CHECK(after("1 neg enter 5 hex byte") == "0 0 FF 5");       // as it would be shown on the display
    CHECK(after("1 neg enter 5 hex byte drop") == "0 0 0 FF");
    CHECK(after("hex F enter 1 +") == "0 0 0 10");
    CHECK(after("10 enter 3 hex + dec") == "0 0 0 13");
    CHECK(after("6 enter 3 hex and") == "0 0 0 2");
    start();
    press("10 enter 3 hex +");
    CHECK(history() == "10[dec] 3 + = D");
    core_press(IDC_BIT_FIRST + 1);
    CHECK(all() == "0 0 0 F");
}

TEST_CASE("to and from this mode")
{
    prepare();
    core_set_layout(LAYOUT_SCIENTIFIC);
    press("2 + 3 * 7");
    core_set_layout(LAYOUT_RPN);                                // the number stays, the calculation does not
    CHECK(all() == "0 0 0 7");
    press("5 +");
    CHECK(all() == "0 0 0 12");
    press("1 enter 2");
    core_set_layout(LAYOUT_STANDARD);
    CHECK(std::string(core_display()) == "2.");
    press("+ 3 =");
    CHECK(std::string(core_display()) == "5.");
    CHECK_FALSE(core_history_rpn(0));
    CHECK(core_history_rpn(1));
    core_set_layout(LAYOUT_RPN);
    press("1 enter 0 /");
    core_set_layout(LAYOUT_SCIENTIFIC);                         // but not an error
    CHECK(std::string(core_display()) == "0.");
    press("9 inv x^2");
    core_set_layout(LAYOUT_RPN);
    press("4");
    CHECK(all() == "0 0 3 4");
}

TEST_CASE("keys")
{
    start();
    const auto key = [](char ch, int code = 0) { return core_key(ch, code, 0, onPage, nullptr); };
    CHECK(key(0, CORE_KEY_RETURN) == IDC_BUTTON_EQU);
    CHECK(key('%') == IDC_BUTTON_PERCENT);
    CHECK(key('(') == IDC_BUTTON_SWAP);
    CHECK(key(')') == IDC_BUTTON_DROP);
    CHECK(key(0, CORE_KEY_F3) == IDC_RADIO_RAD);
    core_set_layout(LAYOUT_SCIENTIFIC);
    CHECK(core_key('%', 0, 0, everything, nullptr) == IDC_BUTTON_MOD);
}

// free42.txt: see test_stack. Here every number is typed digit by digit
TEST_CASE("random keys give what Free42 gives")
{
    std::ifstream f(TEST_DATA "/free42.txt", std::ios::binary);
    REQUIRE(f);
    static const std::map<std::string, std::string> names = {
        { "e", "enter" }, { "s", "swap" }, { "d", "drop" }, { "p", "%" }, { "n", "neg" }, { "x", "ce" },
        { "+", "+" }, { "-", "-" }, { "*", "*" }, { "/", "/" },
    };
    int sequences = 0;
    for (std::string in, line; std::getline(f, in) && std::getline(f, line); sequences++) {
        start();
        std::istringstream keys(in);
        for (std::string k; keys >> k;) {
            const auto name = names.find(k);
            if (name == names.end()) press("inv inv " + k);     // two numbers without Enter between them
            else                     press(name->second);
            if (std::string(core_display()) == "Error") press("ce");
        }
        const auto want = split(line, ' ');
        std::istringstream got(all());
        std::string t, z, y, x;
        got >> t >> z >> y >> x;
        const std::string shown[] = { x, y, z, t };
        CAPTURE(in, line, all());
        for (int i = 0; i < 4; i++) {
            double a = 0, b = 0;
            CHECK((toDouble(shown[i], &a) && toDouble(want[i], &b) && std::abs(a - b) <= 1e-9 + 1e-13 * std::abs(b)));
        }
    }
    CHECK(sequences == 2000);
}
