/*
 * Reverse Polish notation, as in the calculators of HP: 2 Enter 3 + is 5.
 *
 * Four numbers, one above the other: X is the number on the display and comes from there, Y, Z and T are kept here.
 * What is pushed out at the top is lost; after an operator the top one stays there, too.
 * After an error (calc.is_nan) everything is as before it, and x means nothing.
 */
#ifndef STACK_H
#define STACK_H
#include "operand.h"

class Stack {
public:
    enum { Y, Z, T, LEVELS };
    explicit Stack(value_text_t value_text) : value_text(value_text) { clear(); }

    /* x: the number on the display, then the one to show */
    void enter(operand_t *x);
    void operation(operand_t *x, unsigned int op);      /* y op x; op: RPN_OPERATOR_* */
    void percent(operand_t *x);                         /* x percent of y, which stays: 200 Enter 10 % + is 220 */
    void swap(operand_t *x);
    void drop(operand_t *x);                            /* a 0 comes at the top */
    void clear();

    /* What happened to the number on the display */
    void number_follows(const operand_t &x);            /* a new one comes, typed or from elsewhere; x: the one before */
    void number_changed() { lift = true; }              /* a function or the other sign */
    void number_deleted() { lift = false; }

    /* In the current base and size, which may be others than when it was entered. This is what is shown and calculated with */
    operand_t operator[](int level) const;
    /* The lines of the history whose text is in that of the last result */
    unsigned int used_x() const { return used[0]; }
    unsigned int used_y() const { return used[1]; }

private:
    void push(const operand_t &x);
    void pop();
    void forget_source(operand_t *x) const;             /* goes on with the value alone */
    void join(operand_t *x, operand_t *y, unsigned int op);

    value_text_t value_text;
    operand_t    levels[LEVELS];
    bool         lift;                                  /* the next number pushes this one up; not after Enter: it is up already */
    unsigned int used[2] = { 0, 0 };
};
#endif
