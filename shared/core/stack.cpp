/* Reverse Polish notation: see stack.h. What it does is what an HP-42S does */
#include "stack.h"
#include <utility>

/* Goes on with the value alone */
static void forget_source(operand_t *x, value_text_t value_text)
{
    x->source = expr_t();
    x->source.text = value_text(*x);
    x->source.number = true;
}

/* "2 3 +": in the order of the keys, so it needs no parentheses */
static void join(operand_t *x, const operand_t &y, unsigned int op)
{
    x->source.text = y.source.text + " " + x->source.text + " " + operator_text(op);
    x->source.number = false;
}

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

void Stack::push(const operand_t &x)
{
    levels[T] = levels[Z];
    levels[Z] = levels[Y];
    levels[Y] = x;
}

void Stack::pop()
{
    levels[Y] = levels[Z];
    levels[Z] = levels[T];
}

/* The number may have been entered in another base */
static void show(operand_t *x)
{
    num_change_base(&x->number, x->base, calc.base);
    x->base = calc.base;
}

void Stack::mark_base(const char *name)
{
    for (operand_t &level : levels) {
        if (level.source.text.back() == ']') continue;
        forget_source(&level, value_text);
        level.source.text += name;
        level.source.number = false;
    }
}

void Stack::enter(const operand_t &x)
{
    push(x);
    lift = false;
}

void Stack::number_follows(const operand_t &x)
{
    if (lift) push(x);
    lift = true;
}

void Stack::operation(operand_t *x, unsigned int op)
{
    operand_t y = levels[Y];
    if (y.source.text.size() + x->source.text.size() > expr_t::MAX_LENGTH) {        /* a very long chain */
        forget_source(&y, value_text);
        forget_source(x, value_text);
    }
    run_operator(x, &y, x, op);
    if (calc.is_nan) return;
    join(x, y, op);
    pop();
    lift = true;
}

void Stack::percent(operand_t *x)
{
    operand_t   y = levels[Y];
    calc_node_t hundred;
    hundred.base = calc.base;
    num_from_int(&hundred.number, 100);
    run_operator(x, &y, x, RPN_OPERATOR_MULT);
    if (!calc.is_nan) run_operator(x, x, &hundred, RPN_OPERATOR_DIV);
    if (calc.is_nan) return;
    x->source.text += " %";                             /* the next operator puts y before it: 200 10 % + */
    x->source.number = false;
    lift = true;
}

void Stack::swap(operand_t *x)
{
    std::swap(*x, levels[Y]);
    show(x);
    lift = true;
}

void Stack::drop(operand_t *x)
{
    *x = levels[Y];
    pop();
    levels[T] = zero();
    show(x);
    lift = true;
}
