// Reverse Polish notation alone: no display, no keys. shared/core/stack.h needs nothing else
#include "catch_amalgamated.hpp"
#include "stack.h"
#include "keys.h"
#include <cstring>
#include <fstream>

namespace {
std::string text(const calc_node_t &value)
{
    char buffer[MAX_CALC_SIZE];
    calc_number_t number = value.number;
    prepare_rpn_result_2(&number, buffer, sizeof buffer, IDC_RADIO_DEC);
    return buffer;
}

struct Desk {
    Stack stack { text };
    operand_t x;                                // "the display"

    Desk() { core_reset(); }                    // the engine: Dec, no error
    void number(const std::string &digits)
    {
        stack.number_follows(x);
        x = operand_t();
        std::strcpy(calc.buffer, digits.c_str());
        convert_text2number_2(&x.number);
        x.base = calc.base;
        x.source.text = digits;
        x.source.number = true;
    }
    // "2 e 3 +": e Enter, s swap, d drop, p percent, n the other sign, x delete
    void keys(const std::string &line)
    {
        std::istringstream in(line);
        for (std::string k; in >> k;) {
            if (k == "e")      stack.enter(&x);
            else if (k == "s") stack.swap(&x);
            else if (k == "d") stack.drop(&x);
            else if (k == "p") stack.percent(&x);
            else if (k == "n") { rpn_sign(&x.number); stack.number_changed(); }
            else if (k == "x") { rpn_zero(&x.number); stack.number_deleted(); }
            else if (k == "+") stack.operation(&x, RPN_OPERATOR_ADD);
            else if (k == "-") stack.operation(&x, RPN_OPERATOR_SUB);
            else if (k == "*") stack.operation(&x, RPN_OPERATOR_MULT);
            else if (k == "/") stack.operation(&x, RPN_OPERATOR_DIV);
            else number(k);
        }
    }
    // From the top: "T Z Y X"
    std::string all() const { return text(stack[Stack::T]) + " " + text(stack[Stack::Z]) + " " + text(stack[Stack::Y]) + " " + text(x); }
    std::string after(const std::string &line) { keys(line); return all(); }
};
}

TEST_CASE("Enter and the operators")
{
    CHECK(Desk().after("2 e 3 +") == "0 0 0 5");
    CHECK(Desk().after("10 e 4 -") == "0 0 0 6");               // y - x
    CHECK(Desk().after("2 e 3 + 4 *") == "0 0 0 20");           // a result goes up by itself
    CHECK(Desk().after("2 e 3 e 4 * +") == "0 0 0 14");
    CHECK(Desk().after("3 e *") == "0 0 0 9");
    CHECK(Desk().after("1 e 3 / 3 *") == "0 0 0 1");
    CHECK(Desk().after("5 +") == "0 0 0 5");                    // never empty: zeros above
}

TEST_CASE("four numbers")
{
    CHECK(Desk().after("1 e 2 e 3 e 4") == "1 2 3 4");
    CHECK(Desk().after("1 e 2 e 3 e 4 e 5") == "2 3 4 5");      // the first one is lost
    CHECK(Desk().after("1 e 2 e 3 e 4 +") == "1 1 2 7");        // the top one stays, too
    CHECK(Desk().after("1 e 2 e 3 e 4 + + + +") == "1 1 1 11");
    CHECK(Desk().after("5 e e e * * *") == "5 5 5 625");
    CHECK(Desk().after("1 e 2 e 3 e 4 d") == "0 1 2 3");
    CHECK(Desk().after("1 e 2 e 3 e 4 s") == "1 2 4 3");
    CHECK(Desk().after("1 e 2 s 5") == "0 2 1 5");              // after swap and drop the next number goes up
    CHECK(Desk().after("1 e 2 e 3 d 5") == "0 1 2 5");
}

TEST_CASE("percent leaves the number it was taken of")
{
    Desk d;
    CHECK(d.after("200 e 10 p") == "0 0 200 20");
    CHECK(d.after("+") == "0 0 0 220");
    CHECK(d.x.source.text == "200 10 % +");
}

TEST_CASE("the text is in the order of the keys")
{
    Desk d;
    d.keys("2 e 3 +");
    CHECK(d.x.source.text == "2 3 +");
    d.keys("4 e 5 - *");
    CHECK(d.x.source.text == "2 3 + 4 5 - *");
    CHECK_FALSE(d.x.source.number);
    for (int i = 0; i < 400; i++) d.keys("1 +");
    CHECK(d.x.source.text.size() <= expr_t::MAX_LENGTH);
}

TEST_CASE("the number on the display is deleted, changed, and all are cleared")
{
    Desk d;
    d.keys("1 e 2 +");
    d.stack.number_deleted();                   // the next number comes in its place
    CHECK(d.after("7") == "0 0 0 7");
    d.keys("e");
    d.stack.number_changed();                   // Enter and a function: the result is a new number
    CHECK(d.after("8") == "0 7 7 8");
    d.stack.clear();
    CHECK(d.all() == "0 0 0 8");
    CHECK(d.after("9") == "0 0 0 9");
}

TEST_CASE("an error leaves the numbers in their places")
{
    Desk d;
    d.keys("1 e 2 e 3 e 0");
    const operand_t before = d.x;
    d.keys("/");
    CHECK(calc.is_nan);
    calc.is_nan = false;
    d.x = before;
    CHECK(d.all() == "1 2 3 0");
}

TEST_CASE("a number from another base")
{
    Desk d;
    d.number("-1");
    d.keys("e");
    num_change_base(&d.x.number, IDC_RADIO_DEC, IDC_RADIO_HEX);
    calc.base = d.x.base = IDC_RADIO_HEX;
    d.keys("d");
    CHECK(text(d.x) == "18446744073709551615");                 // Hex has no sign
    CHECK(d.x.base == IDC_RADIO_HEX);
}

namespace {
bool same(const calc_node_t &a, const std::string &b)               // Free42 has 34 digits: 1 / 3 * 3 is not quite 1 there
{
    calc_number_t want, difference;
    double d;
    std::strcpy(calc.buffer, b.c_str());
    convert_text2number_2(&want);
    op_sub(&difference, &a.number, &want);
    calc_node_t node;
    node.number = difference;
    return toDouble(text(node), &d) && std::abs(d) < 1e-15;
}
}

// free42.txt: random keys, then the whole stack as Free42 3.5.7 shows it, "X Y Z T"; the author's program for Linux
TEST_CASE("the whole stack after random keys is as in Free42")
{
    std::ifstream f(TEST_DATA "/free42.txt", std::ios::binary);
    REQUIRE(f);
    int sequences = 0;
    for (std::string in, line; std::getline(f, in) && std::getline(f, line); sequences++) {
        const auto want = split(line, ' ');
        REQUIRE(want.size() == 4);
        Desk d;
        std::istringstream keys(in);
        for (std::string k; keys >> k;) {
            const operand_t before = d.x;
            d.keys(k);
            if (calc.is_nan) { calc.is_nan = false; d.x = before; }     // Free42 only says so, and goes on
        }
        CAPTURE(in, line, d.all());
        CHECK((same(d.x, want[0]) && same(d.stack[Stack::Y], want[1]) && same(d.stack[Stack::Z], want[2]) && same(d.stack[Stack::T], want[3])));
    }
    CHECK(sequences == 2000);
}

// The examples of tests/xp.txt up to the first "=", put into the other order, must give what they say there
TEST_CASE("the same results as in the recording of the Windows XP calculator")
{
    std::ifstream f(TEST_DATA "/xp.txt", std::ios::binary);
    REQUIRE(f);
    int compared = 0;
    for (std::string in, line; std::getline(f, in) && std::getline(f, line);) {
        if (in[0] == '2') continue;
        const auto keys = split(in.substr(2), ' '), shown = split(line, '|');
        std::string number, out;
        std::vector<char> waiting;
        size_t i = 0;
        int depth = 0, deepest = 0;
        bool simple = true, parsed = false;
        const auto rank = [](char op) { return op == '(' ? 0 : op == '*' || op == '/' ? 2 : 1; };
        const auto done = [&](int limit) {      // the operators that come before the next one
            for (; !waiting.empty() && rank(waiting.back()) >= limit; waiting.pop_back()) { out += std::string(" ") + waiting.back(); depth--; }
        };
        bool operand = false;                   // the last thing was a number or ")"
        for (; i < keys.size() && simple && !parsed; i++) {
            const std::string &k = keys[i];
            if (k.size() == 1 && (std::isdigit((unsigned char)k[0]) || k[0] == '.')) {
                simple = !(operand && number.empty()) && !(k[0] == '.' && number.find('.') != std::string::npos);
                number += k;
                operand = true;
                continue;
            }
            if (k == "neg" && !number.empty()) {
                number = number[0] == '-' ? number.substr(1) : "-" + number;
                continue;
            }
            if (!number.empty()) {
                simple = number.size() < 30 && number.find_first_of("0123456789") != std::string::npos;
                out += (out.empty() ? "" : " e ") + number;     // the ones too many go away below
                number.clear();
                deepest = std::max(deepest, ++depth);
            }
            if (k == "(" && !operand) { waiting.push_back('('); continue; }
            if (!operand) { simple = false; break; }
            if (k == ")") {
                done(1);
                if (waiting.empty()) simple = false; else waiting.pop_back();
            } else if (k == "=") {
                done(1);
                parsed = waiting.empty();
                break;
            } else if (k == "+" || k == "-" || k == "*" || k == "/") {
                done(rank(k[0]));
                waiting.push_back(k[0]);
                operand = false;
            } else simple = false;
        }
        if (!simple || !parsed || deepest > 4) continue;
        // a result is pushed by the next number itself: Enter is only between two numbers
        std::string program;
        std::istringstream words(out);
        for (std::string w, last; words >> w; last = w) {
            if (w == "e" && last.size() == 1 && std::strchr("+-*/", last[0])) continue;
            program += w + " ";
        }
        std::string want = shown[i];
        const size_t arrow = want.find(" -> ");
        if (arrow != std::string::npos) want = want.substr(arrow + 4);
        if (want.empty() || std::isalpha((unsigned char)want[0])) continue;     // not recorded, or an error
        Desk d;
        d.keys(program);
        std::string got = text(d.x);
        if (got.find('.') == std::string::npos && got.find('e') == std::string::npos) got += ".";
        compared++;
        CAPTURE(in, program);
        CHECK(got == want);
    }
    WARN("results compared: " << compared);
    CHECK(compared > 1500);
}
