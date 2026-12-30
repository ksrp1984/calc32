/* Reverse Polish notation: see stack.h. What it does is what an HP-42S does */
#include "stack.h"
#include <utility>

/* ---------- the texts: "2 3 +", in the order of the keys, so there are no parentheses ---------- */

void Stack::forget_source(operand_t *x) const
{
    x->source = expr_t();
    x->source.text = value_text(*x);
    x->source.number = true;
}

/* Before the operation: what the text of its result will be */
void Stack::join(operand_t *x, operand_t *y, unsigned int op)
{
    if (x->source.text.size() + y->source.text.size() > expr_t::MAX_LENGTH) {       /* a very long chain */
        forget_source(x);
        forget_source(y);
    }
    used[0] = x->source.entry;
    used[1] = y->source.entry;
    if (x->source.below == 0) {
        x->source.text = y->source.text + " " + x->source.text;
        x->source.below = y->source.below + 1;
    }
    if (op != RPN_OPERATOR_PERCENT) x->source.below--;                              /* which leaves y in its place */
    x->source.text += std::string(" ") + (op == RPN_OPERATOR_PERCENT ? "%" : operator_text(op));
    x->source.number = false;
}

/* ---------- the numbers ---------- */

static operand_t zero()
{
    operand_t x;
    rpn_zero(&x.number);
    x.base = IDC_RADIO_DEC;
    x.source.text = "0";
    x.source.number = true;
    return x;
}

void Stack::clear()
{
    for (operand_t &level : levels) level = zero();
    lift = false;
}

operand_t Stack::operator[](int level) const
{
    operand_t x = levels[level];
    if (x.base == IDC_RADIO_DEC && calc.base == IDC_RADIO_DEC) return x;
    const bool other_base = x.base != calc.base;
    const std::string before = other_base ? "" : value_text(x);
    num_change_base(&x.number, x.base, calc.base);
    if (calc.base != IDC_RADIO_DEC) apply_int_mask(&x.number);
    x.base = calc.base;
    if (other_base || value_text(x) != before) forget_source(&x);
    return x;
}

void Stack::push(const operand_t &x)
{
    levels[T] = levels[Z];
    levels[Z] = levels[Y];
    levels[Y] = x;
    for (int i = Y; i < LEVELS; i++) if (levels[i].source.below > T - i) forget_source(&levels[i]);     /* a number below was lost */
}

void Stack::pop()
{
    levels[Y] = levels[Z];
    levels[Z] = levels[T];
}

void Stack::enter(operand_t *x)
{
    push(*x);
    if (x->source.below) forget_source(x);              /* another number is below it now */
    lift = false;
}

void Stack::number_follows(const operand_t &x)
{
    if (lift) push(x);
    lift = true;
}

void Stack::operation(operand_t *x, unsigned int op)
{
    operand_t y = (*this)[Y];
    join(x, &y, op);
    run_operator(x, &y, x, op);
    if (calc.is_nan) return;
    pop();
    lift = true;
}

void Stack::percent(operand_t *x)
{
    operand_t   y = (*this)[Y];
    calc_node_t hundred;
    hundred.base = calc.base;
    num_from_int(&hundred.number, 100);
    join(x, &y, RPN_OPERATOR_PERCENT);
    run_operator(x, &y, x, RPN_OPERATOR_MULT);
    if (!calc.is_nan) run_operator(x, x, &hundred, RPN_OPERATOR_DIV);
    if (!calc.is_nan) lift = true;
}

void Stack::swap(operand_t *x)
{
    operand_t y = (*this)[Y];
    if (x->source.below) forget_source(x);
    if (y.source.below)  forget_source(&y);
    levels[Y] = *x;
    *x = y;
    lift = true;
}

void Stack::drop(operand_t *x)
{
    *x = (*this)[Y];
    pop();
    levels[T] = zero();
    lift = true;
}
