/*
 * The order of operations, as in the Windows XP calculator.
 *
 * The original (exec_* in shared/engine/rpn.cpp) decided "no new number was typed" by looking at the text buffer, so after ")", MR or
 * a lone 0 the next operator threw the pending one away: (1+2)+(3+4)+(5*6) gave 30, 10+0/7 gave 0.
 * Here the last command is remembered instead. The original code is still used when calc_fixes = 0.
 * Unlike XP, standard mode has operator precedence and "x * y % =" is not squared.
 */
#include "operations.h"

/* ---------- the texts ---------- */

static int precedence(unsigned int op)
{
    switch (op) {
    case RPN_OPERATOR_OR:  case RPN_OPERATOR_XOR:  return 1;
    case RPN_OPERATOR_AND:                         return 2;
    case RPN_OPERATOR_ADD: case RPN_OPERATOR_SUB:  return 3;
    case RPN_OPERATOR_POW: case RPN_OPERATOR_SQR:  return 5;
    case RPN_OPERATOR_PARENT:                      return 0;
    default:                                       return 4;    /* * / Mod Lsh Rsh */
    }
}

std::string in_parentheses(const expr_t &e, bool needed)
{
    return e.grouped || needed ? "(" + e.text + ")" : e.text;
}

static const char *sign(unsigned int op)
{
    static const char *const signs[] = {        /* in the order of RPN_OPERATOR_* */
        "", "", "", "Or", "Xor", "And", "Lsh", "Rsh", "+", "-", "*", "/", "Mod", "^", "yroot", ""
    };
    return signs[op];
}

static bool negative(const expr_t &e) { return e.number && e.text[0] == '-'; }

/* The left operand of an operator, and its sign; an empty one is the 0 before "-3". The right one needs parentheses only if it is negative */
static std::string left_text(const expr_t &e, unsigned int op)
{
    const int prec = precedence(op);
    if (e.text.empty()) return op == RPN_OPERATOR_ADD || op == RPN_OPERATOR_SUB ? sign(op) : std::string("0 ") + sign(op) + " ";
    return in_parentheses(e, e.prec < prec || (prec == 5 && negative(e))) + " " + sign(op) + " ";
}

static void join(expr_t *right, const expr_t &left, unsigned int op, const calc_node_t &value, Operations::value_text_t value_text)
{
    expr_t e;
    e.text = left_text(left, op) + in_parentheses(*right, negative(*right));
    e.prec = precedence(op);
    if (e.text.size() > expr_t::MAX_LENGTH) {   /* a very long chain: go on with its value */
        e.text = value_text(value);
        e.prec = expr_t::ATOM;
    }
    *right = e;
}

/* The parentheses stay as they were typed, also around a lone number and around other parentheses */
static void group(expr_t *e)
{
    if (e->grouped) e->text = "(" + e->text + ")";
    e->grouped = true;
}

static void percent_text(expr_t *e)
{
    e->text = in_parentheses(*e, negative(*e)) + "%";
    e->prec = expr_t::ATOM;
    e->number = e->grouped = false;
}

/* ---------- the display ---------- */

void Operations::clear()
{
    pending.clear();
    entered = op_pressed = false;
    repeat_op = 0;
    rpn_zero(&left_value);
}

void Operations::number_follows()
{
    op_pressed = false;
    entered = true;
    finished.clear();
}

/* What "=" gave is still a result then: "(" does not multiply it */
void Operations::number_changed()
{
    if (!finished.empty()) entered = false;
    finished.clear();
}

/* Without anything pending it is the same as C */
void Operations::number_deleted() { entered = !pending.empty(); }

void Operations::mode_changed()
{
    finished.clear();
    if (pending.empty()) entered = false;
}

void Operations::mark_base(const char *name)
{
    auto mark = [name](expr_t &e) {
        if (e.text.empty() || e.text.back() == ']') return;
        e.text = in_parentheses(e, e.prec < expr_t::ATOM || negative(e)) + name;
        e.prec = expr_t::ATOM;
        e.number = e.grouped = false;
    };
    for (operand_t &p : pending) mark(p.source);
    mark(repeat.source);
}

int Operations::parentheses() const
{
    int n = 0;
    for (const operand_t &p : pending) n += p.operation == RPN_OPERATOR_PARENT;
    return n;
}

/* ---------- the expression line ---------- */

/* All that is pending, with this number after it */
std::string Operations::line_with(const expr_t &number) const
{
    std::string line;
    for (const operand_t &p : pending) line += p.operation == RPN_OPERATOR_PARENT ? "(" : left_text(p.source, p.operation);
    const bool first = pending.empty() || pending.back().operation == RPN_OPERATOR_PARENT;
    return line + in_parentheses(number, !first && negative(number));
}

std::string Operations::line(const expr_t &number) const
{
    if (!finished.empty()) return finished;
    std::string line = line_with(entered || pending.empty() ? number : expr_t());
    line.erase(line.find_last_not_of(' ') + 1);             /* 5 + */
    return line;
}

void Operations::function_failed(const expr_t &function)
{
    if (finished.empty() && !function.text.empty()) finished = line_with(function);
}

void Operations::stop(const std::string &line)
{
    if (finished.empty()) finished = line;
    clear();
}

/* ---------- the operations ---------- */

/* Runs the pending operations of at least this precedence, up to the nearest "(" */
void Operations::run(operand_t *x, int min_prec)
{
    while (!pending.empty() && precedence(pending.back().operation) >= min_prec) {
        operand_t left = pending.back();
        pending.pop_back();
        repeat = *x;
        repeat_op = left.operation;
        if (!x->source.text.empty() && x->source.text.back() == '%') {      /* 55 - 19 % = = takes away 10.45 again, not 19% */
            repeat.source.text = value_text(*x);
            repeat.source.number = true;
        }
        run_operator(x, &left, x, left.operation);
        if (calc.is_nan) return;
        join(&x->source, left.source, left.operation, *x, value_text);
    }
}

void Operations::percent(operand_t *x)
{
    calc_node_t left, hundred;
    const unsigned int op = !pending.empty() ? pending.back().operation : (unsigned int)RPN_OPERATOR_PARENT;

    hundred.base = left.base = calc.base;
    num_from_int(&hundred.number, 100);
    expr_t text = x->source;
    percent_text(&text);
    finished = line_with(text);                             /* for an error */
    if (op == RPN_OPERATOR_MULT || op == RPN_OPERATOR_DIV) {
        /* 200 * 10 % is 20 at once. XP shows 20 too, but its "=" then gives 200 * 20 */
        run_operator(x, x, &hundred, RPN_OPERATOR_DIV);
        x->source = text;
        run(x, precedence(op));
        repeat_op = 0;                                      /* 200 * 10 % = stays 20 */
    } else {
        /* 75 + 63 % shows 47.25, "=" adds it */
        rpn_copy(&left.number, op != RPN_OPERATOR_PARENT ? &pending.back().number : &left_value);
        run_operator(x, &left, x, RPN_OPERATOR_MULT);
        run_operator(x, x, &hundred, RPN_OPERATOR_DIV);
        x->source = op != RPN_OPERATOR_PARENT ? text : expr_t();      /* of the last result: only the number is shown */
    }
    if (!calc.is_nan) finished.clear();
    op_pressed = false;
}

void Operations::equal(operand_t *x, bool nothing_typed)
{
    if (!nothing_typed) finished = line_with(x->source) + std::string(size_t(parentheses()), ')') + " =";

    if (pending.empty()) {
        if (repeat_op) {
            run_operator(x, x, &repeat, repeat_op);
            expr_t e = repeat.source;
            join(&e, x->source, repeat_op, *x, value_text);
            x->source = e;
            finished = e.text + " =";
        }
    } else {
        while (!pending.empty() && !calc.is_nan) {
            run(x, 1);
            if (!pending.empty()) {                         /* "=" closes the parentheses */
                pending.pop_back();
                repeat_op = 0;
                group(&x->source);
            }
        }
    }
    left_value = x->number;
    op_pressed = false;
    if (finished.empty()) entered = false;                  /* only "=", or 0 and "=": there is no number */
}

void Operations::operation(operand_t *x, unsigned int op, bool is_zero)
{
    if (op_pressed) {                                       /* 5 + * 3: the operator is replaced */
        *x = pending.back();
        pending.pop_back();
    } else if (!entered && is_zero)                         /* ( - 3: nobody has typed the 0 */
        x->source = expr_t();
    finished = line_with(x->source) + " " + sign(op);        /* for an error */
    run(x, precedence(op));
    op_pressed = true;
    if (calc.is_nan) return;
    x->operation = op;
    pending.push_back(*x);
    finished.clear();
    entered = false;
    x->source = expr_t();                                   /* until the next number the display shows the left operand */
}

void Operations::open(operand_t *x, bool has_number, bool is_zero)
{
    operand_t p;
    /* 2 ( 3 ) is 2 * (3), but not after "=" and not if the number was deleted */
    if (entered && finished.empty() && has_number) operation(x, RPN_OPERATOR_MULT, is_zero);
    if (calc.is_nan) return;
    if (op_pressed) rpn_zero(&x->number);                   /* 2 - ( - 3 ) is 2 - (0 - 3), not 2 - (2 - 3) */
    x->source = expr_t();
    op_pressed = false;
    finished.clear();
    p.operation = RPN_OPERATOR_PARENT;
    pending.push_back(p);
    entered = false;
}

void Operations::close(operand_t *x)
{
    finished = line_with(x->source) + ")";                  /* for an error */
    run(x, 1);
    if (calc.is_nan) return;
    finished.clear();
    pending.pop_back();
    repeat_op = 0;                                          /* "=" must not repeat what was in the parentheses */
    group(&x->source);
}
