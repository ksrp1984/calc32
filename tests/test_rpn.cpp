// The scientific mode in reverse Polish notation, by its keys. The stack alone is in test_stack
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>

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
    CHECK(after("1 enter 2 enter 3 enter 4 drop drop") == "0 0 1 2");
    CHECK(after("1 enter 2 exp") == "0 0 1 2.e+0");
    core_convert(1, 0, 2);                                      // and no unit conversion
    CHECK(all() == "0 0 1 2.e+0");
    CHECK(after("2 enter ( 3 ) +") == "0 0 0 5");               // there are no such buttons here
}

TEST_CASE("correcting a number")
{
    CHECK(after("5 enter 12 back 3") == "0 0 5 13");
    CHECK(after("5 enter 1 back 3") == "0 0 5 3");              // all of it is deleted: the next one comes in its place
    CHECK(after("5 enter 1 back 3 inv inv 4") == "0 5 3 4");
    CHECK(after("5 enter 12 back inv inv 7") == "0 5 1 7");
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
    for (const char *key : { "ms", "m+", "mc", "fe fe" }) {     // the memory has the number now: the next one does not take its place
        CAPTURE(key);
        CHECK(after(std::string("5 enter ") + key + " 6") == "0 5 5 6");
    }
    CHECK(after("5 enter deg 6") == "0 0 5 6");                 // but this is no operation
    CHECK(after("5 enter 12 deg 6") == "0 5 12 6");
    CHECK(after("7 enter 3 enter 3 - exp 5") == "0 7 0 0.e+5"); // 0 is a result here
    CHECK(after("5 inv inv 6") == "0 0 5 6");                   // the typing has ended

    start();
    press("5");
    core_constant("c", "299792458");
    CHECK(all() == "0 0 5 299792458");
    press("*");
    CHECK(history() == "5 c * = 1498962290");
    press("c 3 1/x");
    core_constant("c", "299792458");
    CHECK(std::string(core_stack(0)) == "0.33333333333333333333333333333333");
    press("drop 3 *");
    CHECK(all() == "0 0 0 1");                                  // it went up as it was, not only with the digits that are shown
    core_history_clear();
    press("c 5 enter 299792458 *");
    press("1 enter 1 +");
    core_history_load(1);
    CHECK(all() == "0 1498962290 2 1498962290");
    core_paste("1 234", onPage, nullptr);
    CHECK(all() == "1498962290 2 1498962290 1234");

    start();
    core_stat_open(1);
    press("9 enter 2 dat 4 dat 6 dat 8 dat");                   // the data take the place of each other and do not fill the stack
    CHECK(all() == "0 0 9 8");
    press("ave");
    CHECK(all() == "0 0 9 5");
    core_stat_load(0);
    CHECK(all() == "0 9 5 2");
    press("0 /");
    core_stat_load(1);                                          // after an error, too
    CHECK(all() == "5 2 0 4");
}

TEST_CASE("an error leaves the numbers in their places")
{
    CHECK(after("1 enter 2 enter 3 enter 0 / ce") == "1 2 3 0");
    CHECK(after("1 enter 2 enter 3 enter 0 / ce 5 /") == "2 2 3 0");        // 0 / 5: 5 pushed the 0 up
    CHECK(after("1 enter 2 enter 3 enter 0 / 5 + enter swap drop ce") == "1 2 3 0");
    CHECK(after("1 enter 0 ln ce") == "0 0 1 0");
    CHECK(after("1 enter 0 ln ce exp 5") == "0 1 0 0.e+5");
    CHECK(after("1 enter 0 / c") == "0 0 0 0");
    CHECK(after("4 enter 0 / hex") == "0 0 4 0");
    // there is no such Hex number: CE brings it back with its base, so a look at it loses nothing
    const std::string large = "1.5511187532873822802242430164693e+66";
    CHECK(after("7 enter 51 n! hex") == "0 0 7 Error");
    for (const char *key : { "ce", "dec", "oct ce", "hex ce", "byte ce", "5 enter swap drop ce" }) {
        CAPTURE(key);
        CHECK(after(std::string("7 enter 51 n! hex ") + key) == "0 0 7 " + large);
    }
    CHECK(after("7 enter 51 n! hex ce 5") == "0 7 " + large + " 5");
    // 9.9e+10000 is too large; it can still be corrected, but nothing else goes on with it, as if it was a 0
    CHECK(after("3 enter 99 exp 9999 back back") == "0 0 3 99.e+99");
    for (const char *key : { "enter", "swap", "mr", "pi", "+", "x^2", "ms", "inv" }) {
        CAPTURE(key);
        start();
        press("3 enter 99 exp 9999");
        press(key);
        CHECK(std::string(core_display()) == "Error");
        press("ce");
        CHECK(all() == "0 0 3 0");
    }
    CHECK(after("3 enter 99 exp 9999 drop") == "0 0 0 3");
    CHECK(after("3 enter 99 exp 9999 ce") == "0 0 3 0");
    start();
    press("3 enter 1 + 99 exp 9999");
    core_constant("c", "299792458");
    CHECK(std::string(core_display()) == "Error");
    core_history_load(0);
    CHECK(all() == "0 4 0 4");
    start();
    press("7 enter 0 /");
    CHECK(std::string(core_display()) == "Error");
    CHECK(std::string(core_stack(0)) == "7");                   // still in sight
    press("5");
    CHECK(std::string(core_display()) == "Error");              // looking at it does not take the error away
    core_paste("5", onPage, nullptr);
    CHECK(all() == "0 7 0 5");
    CHECK(core_history_count() == 0);

    // numbers from elsewhere
    start();
    core_stat_open(1);
    press("51 n! dat ms drop 5 enter 7");
    core_paste("1e10000", onPage, nullptr);
    CHECK(all() == "0 0 5 Error");
    press("ce");
    CHECK(all() == "0 0 5 7");
    press("99 exp 9999");
    core_paste("4", onPage, nullptr);
    press("ce");
    CHECK(all() == "0 5 7 0");
    press("drop hex");
    for (int from = 0; from < 3; from++) {
        CAPTURE(from);
        if (from == 0)      core_history_load(0);
        else if (from == 1) core_stat_load(0);
        else                press("mr");
        CHECK(all() == "0 0 5 Error");
        press("ce");
        CHECK(all() == "0 0 5 7");
    }
}

// The digits and the power of ten: "0.50" was typed and .5 comes back, or 99.e+999 and 9.9e+1000
static std::string plain(std::string number)
{
    const size_t e = number.find('e');
    int power = e == std::string::npos ? 0 : std::stoi(number.substr(e + 1));
    number.erase(std::min(e, number.size()));
    const std::string sign = number[0] == '-' ? "-" : "";
    number.erase(0, sign.size());
    const size_t point = std::min(number.find('.'), number.size()), first = number.find_first_not_of("0.");
    if (first == std::string::npos) return "0";
    power += int(point);
    if (point < number.size()) number.erase(point, 1);
    const size_t zeros = number.find_first_not_of('0');
    number.erase(0, zeros);
    number.erase(number.find_last_not_of('0') + 1);
    return sign + number + "e" + std::to_string(power - int(zeros));
}

// Whatever fails, CE brings everything back
TEST_CASE("random keys: an error changes nothing")
{
    static const char *const keys[] = {
        "1", "2", "3", "5", "7", "0", ".", "neg", "back", "enter", "enter", "enter", "swap", "drop", "ce", "+", "-", "*", "/", "%", "mod", "and", "or", "xor", "lsh",
        "x^y", "x^2", "x^3", "sqrt", "1/x", "ln", "log", "sin", "n!", "int", "not", "dms", "pi", "exp", "fe", "inv", "hyp", "rad", "deg", "ms", "mr", "m+",
        "hex", "oct", "bin", "dec", "dec", "dec", "dec", "qword", "byte", "dat", "ave", "sum", "s", "51 n!", "51 n!" };
    std::mt19937 random(1);
    start();
    core_stat_open(1);
    int errors = 0;
    std::string log;
    for (int i = 0; i < 5000; i++) {
        const std::string numbers = all(), memory = core_memory();
        const int data = calc_stat_count(), lines = core_history_count();
        const bool hex = core_checked(IDC_RADIO_HEX), oct = core_checked(IDC_RADIO_OCT), bin = core_checked(IDC_RADIO_BIN);
        std::string key = keys[random() % (sizeof(keys) / sizeof(*keys))];
        switch (random() % 60) {
        case 0: key = "[history]";    core_history_load(int(random() % 5)); break;
        case 1: key = "[statistics]"; core_stat_load(int(random() % 5)); break;
        case 2: key = "[1e10000]";    core_paste("1e10000", onPage, nullptr); break;
        case 3: key = "[c]";          core_constant("c", "299792458"); break;
        case 4: press(key = "enter 99 exp 9999"); break;
        case 5: press(key = "enter 9 exp 9999"); break;         // these take milliseconds, so they do not stay for long
        case 6: case 7: case 8: case 9: core_stat_clear(); press(key = "c"); break;
        default: press(key == "51 n!" ? "enter 51 n!" : key);
        }
        log = (log.size() > 300 ? log.substr(150) : log) + " " + key;
        if (std::string(core_display()) != "Error") continue;
        errors++;
        CAPTURE(log, numbers);
        const size_t x = numbers.rfind(' ') + 1;
        const std::string old = numbers.compare(x, 9, "99.e+9999") == 0 ? "0" : numbers.substr(x);      // typed, but it cannot be a number
        REQUIRE(calc_stat_count() == data);
        REQUIRE(core_history_count() == lines);
        REQUIRE(core_memory() == memory);
        press("ce");
        const std::string now = all();
        CAPTURE(now);
        REQUIRE(now.compare(0, x, numbers, 0, x) == 0);
        REQUIRE(plain(now.substr(x)) == plain(old));
        REQUIRE((core_checked(IDC_RADIO_HEX) == hex && core_checked(IDC_RADIO_OCT) == oct && core_checked(IDC_RADIO_BIN) == bin));
    }
    CHECK(errors > 250);
}

TEST_CASE("an error does not touch the history")
{
    start();
    press("2 enter 3 + 0 /");
    CHECK(history() == "2 3 + = 5");
    press("c 1 enter 6 - ln");
    CHECK(history() == "1 6 - = -5; 2 3 + = 5");
    press("ce 2 *");
    CHECK(history() == "1 6 - 2 * = -10; 2 3 + = 5");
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
    press("1 enter 2 + 3 enter 4 + 5 enter 6 +");
    CHECK(core_history_count() == 3);
    press("7 + + +");                                           // the 3 was at the top
    CHECK(history() == "1 2 + 3 4 + 5 6 + 7 + + + = 28");
    press("c hex F enter 1 + enter 2 *");
    CHECK(history() == "F 1 + 2 * = 20; 1 2 + 3 4 + 5 6 + 7 + + + = 28");

    // a percentage has the number that it was taken of, whatever it is used for; if that one is not below it any more, it is a number itself
    const auto lines = [](const std::string &keys) { start(); press(keys); return history(); };
    CHECK(lines("200 enter 10 % inv x^2") == "200 10 % sqrt = 4.4721359549995793928183473374626");
    CHECK(lines("200 enter 10 % neg +") == "200 10 % +/- + = 180");
    CHECK(lines("200 enter 10 % 3 * +") == "200 10 % 3 * + = 260");
    CHECK(lines("200 enter 10 % %") == "200 10 % % = 40");
    CHECK(lines("200 enter 10 % 50 % + +") == "200 10 % 50 % + + = 230");
    CHECK(lines("200 enter 10 % enter +") == "200 10 % 20 + = 40");
    CHECK(lines("5 enter neg") == "");
    CHECK(lines("5 enter neg 3 +") == "-5 3 + = -2");
    CHECK(lines("hex F F F F enter 2 byte /") == "FF 2 / = 7F");
    CHECK(lines("200 enter 10 % enter neg") == "200 10 % = 20");            // here 20 is a plain number, like a typed one
    CHECK(lines("200 enter 10 % swap neg swap neg") == "200 10 % = 20");
    CHECK(lines("200 enter 10 % swap -") == "20 200 - = -180; 200 10 % = 20");
    CHECK(lines("200 enter 10 % 1 enter 2 enter 3 + + +") == "20 1 2 3 + + + = 26; 200 10 % = 20");      // 200 was pushed out
    CHECK(lines("80 enter 16 % 18 % 4 enter drop drop /") == "12.8 2.304 / = 5.5555555555555555555555555555556; 80 16 % 18 % = 2.304");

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

// Spaces separate the numbers, so there are none within them; the results are as on the display
TEST_CASE("groups of digits")
{
    prepare();
    core_set_locale(",", " ");
    core_set_layout(LAYOUT_RPN);
    core_set_grouping(1);
    press("1234567 enter 1000 +");
    CHECK(history() == "1234567 1000 + = 1 235 567");
    press("enter 7654321 -");
    CHECK(history() == "1234567 1000 + 7654321 - = -6 418 754");
    CHECK(std::string(core_stack(0)) == "0");
    press("enter");
    CHECK(std::string(core_stack(0)) == "-6 418 754");
    press("0 /");
    CHECK(std::string(core_stack(0)) == "-6 418 754");          // also next to an error
    press("c hex F F F F F enter 1 +");
    CHECK(std::string(core_history_expression(0)) == "FFFFF 1 +");
    CHECK(std::string(core_history_result(0)) == "10 0000");
}

TEST_CASE("a very long chain")
{
    start();
    press("1 enter");
    for (int i = 0; i < 1500; i++) press("1 +");
    CHECK(all() == "0 0 0 1501");
    CHECK(core_history_count() > 3);                            // the parts of it
    CHECK(core_history_count() < 10);
    for (int i = 0; i < core_history_count(); i++) CHECK(std::string(core_history_expression(i)).size() < 1100);
    for (int i = 0; i < 600; i++) press("neg");
    CHECK(all() == "0 0 0 1501");
    CHECK(std::string(core_history_expression(0)).size() < 1100);
    press("c 200 enter 10");
    for (int i = 0; i < 600; i++) press("%");                   // 10 % of 200, 20 % of 200, 40 % ...
    CHECK(std::string(core_stack(0)) == "200");
    CHECK(std::string(core_history_expression(0)).size() < 1100);
}

TEST_CASE("number bases")
{
    CHECK(after("255 enter hex") == "0 0 FF FF");
    CHECK(after("1 neg enter 5 hex byte") == "0 0 FF 5");       // as it would be shown on the display
    CHECK(after("1 neg enter 5 hex byte drop") == "0 0 0 FF");
    CHECK(after("hex F enter 1 +") == "0 0 0 10");
    CHECK(after("10 enter 3 hex + dec") == "0 0 0 13");
    CHECK(after("6 enter 3 hex and") == "0 0 0 2");
    // what is seen is what is calculated, but only looking at the number in another base changes nothing above it
    CHECK(after("1 . 5 enter 2 hex") == "0 0 1 2");
    CHECK(after("1 . 5 enter 2 hex *") == "0 0 0 2");
    CHECK(after("1 . 5 enter 2 hex dec *") == "0 0 0 3");
    CHECK(after("1 . 5 enter 2 hex swap") == "0 0 2 1");
    CHECK(after("hex F F F F enter 2 byte") == "0 0 FF 2");
    CHECK(after("hex F F F F enter 2 byte /") == "0 0 0 7F");
    CHECK(after("hex F F F F enter 2 byte word /") == "0 0 0 7FFF");
    CHECK(after("5 neg enter 1 hex dec +") == "0 0 0 -4");
    // a number that Hex does not have harms no other one
    CHECK(after("51 n! enter 5 enter 3 hex") == "0 Error 5 3");
    CHECK(after("51 n! enter 5 enter 3 hex +") == "0 0 Error 8");
    CHECK(after("51 n! enter 5 enter 3 hex + +") == "0 0 Error Error");
    CHECK(after("51 n! enter 5 enter 3 hex + + ce") == "0 0 Error 8");
    CHECK(after("51 n! enter 5 hex drop ce ms c mr") == "0 0 0 5");
    CHECK(after("51 n! enter 5 hex dec") == "0 0 1.5511187532873822802242430164693e+66 5");
    start();
    press("10 enter 3 hex +");
    CHECK(history() == "A 3 + = D");
    core_press(IDC_BIT_FIRST + 1);
    CHECK(all() == "0 0 0 F");
    press("c dec 2 enter 3 + hex 2 *");                         // the line of the 5 stays: here it is another number
    CHECK(history() == "5 2 * = A; 2 3 + = 5; A 3 + = D");
    press("dec c hex F F enter dec 1 +");
    CHECK(std::string(core_history_expression(0)) == "255 1 +");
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

// free42.txt: see test_stack. Here every number is typed digit by digit. free42-functions.txt: the same with functions, pi and the memory
TEST_CASE("random keys give what Free42 gives")
{
    const bool functions = GENERATE(false, true);
    std::ifstream f(functions ? TEST_DATA "/free42-functions.txt" : TEST_DATA "/free42.txt", std::ios::binary);
    REQUIRE(f);
    static const std::map<std::string, std::string> names = {
        { "e", "enter" }, { "s", "swap" }, { "d", "drop" }, { "p", "%" }, { "n", "neg" }, { "x", "ce" },
        { "+", "+" }, { "-", "-" }, { "*", "*" }, { "/", "/" }, { "pow", "x^y" }, { "mod", "mod" }, { "pi", "pi" }, { "ms", "ms" }, { "mr", "mr" }, { "mp", "m+" },
        { "sqrt", "inv x^2" }, { "sqr", "x^2" }, { "inv", "1/x" }, { "ln", "ln" }, { "log", "log" }, { "exp", "inv ln" }, { "ten", "inv log" }, { "fact", "n!" },
        { "sin", "sin" }, { "cos", "cos" }, { "tan", "tan" }, { "asin", "inv sin" }, { "acos", "inv cos" }, { "atan", "inv tan" }, { "int", "int" }, { "frac", "inv int" },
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
    CHECK(sequences == (functions ? 1000 : 2000));
}
