/*
 * The order of operations: what the operators, "=", "%" and parentheses do, as in the Windows XP calculator.
 *
 * It gets the number on the display and gives back the one to show. It does not know the display, the keys and the memory,
 * and they do not know what is pending here.
 */
#ifndef OPERATIONS_H
#define OPERATIONS_H
#include "operand.h"
#include <vector>

std::string in_parentheses(const expr_t &e, bool needed);

class Operations {
public:
    explicit Operations(value_text_t value_text) : value_text(value_text) { clear(); }

    /* x: the number on the display, then the result. After an error (calc.is_nan) it means nothing */
    void operation(operand_t *x, unsigned int op, bool is_zero);        /* op: RPN_OPERATOR_*; is_zero: the display shows 0 */
    void percent(operand_t *x);
    void equal(operand_t *x, bool nothing_typed);
    void open(operand_t *x, bool has_number, bool is_zero);             /* has_number: it was not deleted */
    void close(operand_t *x);
    void clear();

    /* What happened to the number on the display */
    void number_follows();              /* a new one, typed or from elsewhere */
    void number_changed();              /* edited, or shown in another base or size */
    void number_deleted();
    void mode_changed();
    void mark_base(const char *name);   /* the operands entered before get the name of their base */

    bool empty() const { return pending.empty(); }
    int  parentheses() const;           /* how many are open */
    bool number_is_old() const { return op_pressed || !finished.empty(); }      /* the display shows an operand or a result */

    /* The expression line */
    std::string line(const expr_t &number) const;
    const std::string &finished_line() const { return finished; }
    void function_failed(const expr_t &function);
    void stop(const std::string &line);                 /* an error: nothing goes on after it; line: what led to it */

private:
    void        run(operand_t *x, int min_prec);
    std::string line_with(const expr_t &number) const;

    value_text_t           value_text;
    std::vector<operand_t> pending;     /* the left operands with their operators, and "(" */
    std::string            finished;    /* the calculation that "=" or an error has ended */
    bool                   entered;     /* a number follows the last operator or "("; until then the display shows an older one */
    bool                   op_pressed;  /* the last command was a binary operator */
    calc_number_t          left_value;  /* what a percentage is taken of */
    operand_t              repeat;      /* 5 + 3 = = : the operand to repeat, */
    unsigned int           repeat_op;   /* and its operator; 0: none */
};
#endif
