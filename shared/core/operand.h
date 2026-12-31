/*
 * A number with the text it came from. The order of operations (operations.h, stack.h) works with these.
 */
#ifndef OPERAND_H
#define OPERAND_H
#include "backend.h"            // shared/engine/ (Ratpack) or tests/reactos-engine/ (double)
#include <string>

/* What was calculated, as text: for the history and the expression line.
 * Every value carries the text it came from; the calculation itself does not depend on it. */
struct expr_t {
    std::string text;
    int  prec    = ATOM;                /* of the last operator in the text */
    bool number  = false;               /* a plain number, nothing was calculated yet */
    bool grouped = false;               /* the user put it in parentheses (the outer ones are not in the text) */
    int  below   = 0;                   /* there: how many of the numbers below it the text has, too: 200 in "200 10 %"; the next operator takes one */
    unsigned entry = 0;                 /* reverse Polish notation: the line of the history with this result; 0: there is none */
    enum { ATOM = 9, MAX_LENGTH = 1000 };
};
struct operand_t : calc_node_t {
    expr_t source;
};

typedef std::string (*value_text_t)(const calc_node_t &value);         /* a number as the display shows it */

inline const char *operator_text(unsigned int op)
{
    static const char *const signs[] = {        /* in the order of RPN_OPERATOR_* */
        "", "", "", "Or", "Xor", "And", "Lsh", "Rsh", "+", "-", "*", "/", "Mod", "^", "yroot", ""
    };
    return signs[op];
}
#endif
