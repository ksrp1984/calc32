// The order of operations alone: no display, no keys. shared/core/operations.h needs nothing else
#include "catch_amalgamated.hpp"
#include "operations.h"

namespace {
std::string text(const calc_node_t &value)
{
    char buffer[MAX_CALC_SIZE];
    calc_number_t number = value.number;
    prepare_rpn_result_2(&number, buffer, sizeof buffer, IDC_RADIO_DEC);
    return buffer;
}

struct Desk {
    Operations operations { text };
    operand_t x;                                // "the display"

    Desk() { core_reset(); }                    // the engine: Dec, no error
    void number(int n)
    {
        x = operand_t();
        num_from_int(&x.number, n);
        x.base = calc.base;
        x.source.text = std::to_string(n);
        x.source.number = true;
        operations.number_follows();
    }
    std::string op(unsigned int o) { operations.operation(&x, o, false); return text(x); }
    std::string equal() { operations.equal(&x, false); return text(x); }
};
}

TEST_CASE("precedence, and repeating with =")
{
    Desk d;
    d.number(2);
    CHECK(d.op(RPN_OPERATOR_ADD) == "2");
    d.number(3);
    CHECK(d.op(RPN_OPERATOR_MULT) == "3");
    CHECK_FALSE(d.operations.empty());
    d.number(4);
    CHECK(d.operations.line(d.x.source) == "2 + 3 * 4");
    CHECK(d.equal() == "14");
    CHECK(d.x.source.text == "2 + 3 * 4");
    CHECK(d.operations.finished_line() == "2 + 3 * 4 =");
    CHECK(d.operations.empty());
    CHECK(d.equal() == "26");                   // the last one that ran was "+ 12"; calc.exe of XP gives 26, too
}

TEST_CASE("another operator takes the place of the last one")
{
    Desk d;
    d.number(5);
    d.op(RPN_OPERATOR_ADD);
    CHECK(d.operations.number_is_old());
    d.op(RPN_OPERATOR_MULT);
    d.number(3);
    CHECK_FALSE(d.operations.number_is_old());
    CHECK(d.equal() == "15");
}

TEST_CASE("parentheses and percent")
{
    Desk d;
    d.number(2);
    d.operations.open(&d.x, true, false);       // 2 ( is 2 * (
    CHECK(d.operations.parentheses() == 1);
    d.number(3);
    d.op(RPN_OPERATOR_ADD);
    d.number(4);
    d.operations.close(&d.x);
    CHECK(text(d.x) == "7");
    CHECK(d.x.source.grouped);
    CHECK(d.operations.parentheses() == 0);
    CHECK(d.equal() == "14");

    d.number(200);
    d.op(RPN_OPERATOR_ADD);
    d.number(10);
    d.operations.percent(&d.x);
    CHECK(text(d.x) == "20");
    CHECK(d.equal() == "220");
}

TEST_CASE("an error, and two of them side by side")
{
    Desk d;
    Operations other(text);                     // nothing is shared between them
    d.number(1);
    d.op(RPN_OPERATOR_DIV);
    d.number(0);
    CHECK(other.empty());
    d.operations.equal(&d.x, false);
    CHECK(calc.is_nan);
    d.operations.stop("not this line");
    CHECK(d.operations.finished_line() == "1 / 0 =");
    CHECK(d.operations.empty());
    calc.is_nan = false;
    d.operations.clear();
    d.number(6);
    CHECK(d.op(RPN_OPERATOR_SUB) == "6");
    d.number(1);
    CHECK(d.equal() == "5");
}
