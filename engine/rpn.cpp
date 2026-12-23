// Operator stack with precedence. The algorithm comes from rpn_ieee.c of ReactOS Calc
// (Copyright 2007-2017 Carlo Bramini, GNU LGPL 2.1 or later), numbers by Ratpack.
#include "backend.h"
#include <vector>

static std::vector<calc_node_t> stack;
static bool percent_mode;

// ---------- Hex, Oct, Bin: 64-bit integers ----------

typedef unsigned long long u64;
typedef long long i64;
#define INT_OP(name, expr) \
    static void name(calc_number_t *r, const calc_number_t *x, const calc_number_t *y) \
    { const i64 a = num_to_i64(x), b = num_to_i64(y); (void)a; (void)b; num_from_i64(r, i64(expr)); }

static i64 fail() { calc.is_nan = TRUE; return 0; }
static i64 int_div(i64 a, i64 b) { return b == 0 ? fail() : b == -1 ? i64(0 - u64(a)) : a / b; }
static i64 int_mod(i64 a, i64 b) { return b == 0 ? fail() : b == -1 ? 0 : a % b; }
static i64 int_pow(i64 a, i64 b)
{
    if (b < 0) return a == 0 ? fail() : a == 1 ? 1 : a == -1 ? (b & 1 ? -1 : 1) : 0;
    u64 r = 1, m = u64(a);
    for (; b; b >>= 1, m *= m) if (b & 1) r *= m;
    return i64(r);
}
INT_OP(add_i, u64(a) + u64(b))
INT_OP(sub_i, u64(a) - u64(b))
INT_OP(mul_i, u64(a) * u64(b))
INT_OP(div_i, int_div(a, b))
INT_OP(mod_i, int_mod(a, b))
INT_OP(pow_i, int_pow(a, b))
INT_OP(shl_i, u64(a) << (b & 63))
INT_OP(shr_i, a >> (b & 63))
static void root_i(calc_number_t *r, const calc_number_t *a, const calc_number_t *b)
{
    op_root(r, a, b);                               // Ratpack returns an exact root as an integer
    if (!calc.is_nan) num_from_i64(r, num_to_i64(r));
}

// ---------- percent ----------

static void percent_of(calc_number_t *r, const calc_number_t *a, const calc_number_t *b)
{
    calc_number_t hundred, t;
    num_from_int(&hundred, 100);
    op_mul(&t, a, b);
    op_div(r, &t, &hundred);
}
static void add_p(calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { calc_number_t p; percent_of(&p, a, b); op_add(r, a, &p); }
static void sub_p(calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { calc_number_t p; percent_of(&p, a, b); op_sub(r, a, &p); }
static void div_p(calc_number_t *r, const calc_number_t *a, const calc_number_t *b)
{
    calc_number_t hundred, t;
    num_from_int(&hundred, 100);
    op_mul(&t, a, &hundred);
    op_div(r, &t, b);
}

static const struct {
    unsigned int  prec;
    operator_call op_f, op_i, op_p;
} operator_list[] = {
    { 0, nullptr, nullptr, nullptr    },            // RPN_OPERATOR_PARENT
    { 0, nullptr, nullptr, nullptr    },            // RPN_OPERATOR_PERCENT
    { 0, nullptr, nullptr, nullptr    },            // RPN_OPERATOR_EQUAL
    { 1, op_or,   op_or,   nullptr    },
    { 2, op_xor,  op_xor,  nullptr    },
    { 3, op_and,  op_and,  nullptr    },
    { 4, op_shl,  shl_i,   nullptr    },
    { 4, op_shr,  shr_i,   nullptr    },
    { 5, op_add,  add_i,   add_p      },
    { 5, op_sub,  sub_i,   sub_p      },
    { 6, op_mul,  mul_i,   percent_of },
    { 6, op_div,  div_i,   div_p      },
    { 6, op_mod,  mod_i,   nullptr    },
    { 7, op_pow,  pow_i,   nullptr    },
    { 7, op_root, root_i,  nullptr    },
};

void run_operator(calc_node_t *result, calc_node_t *a, calc_node_t *b, unsigned int operation)
{
    const bool a_dec = a->base == IDC_RADIO_DEC, b_dec = b->base == IDC_RADIO_DEC;
    calc_number_t r;
    operator_call op;

    if (a_dec || b_dec) {
        op = percent_mode ? operator_list[operation].op_p : operator_list[operation].op_f;
        percent_mode = false;
    } else
        op = operator_list[operation].op_i;
    if (op == nullptr) { calc.is_nan = TRUE; return; }      // 5 Mod 3 %

    calc_number_t x = a->number, y = b->number;
    if (a_dec != b_dec) {                                   // the base was changed between the operands
        if (!a_dec) num_change_base(&x, a->base, IDC_RADIO_DEC);
        if (!b_dec) num_change_base(&y, b->base, IDC_RADIO_DEC);
    }
    op(&r, &x, &y);
    if (calc.is_nan) return;
    if (!b_dec) apply_int_mask(&r);
    result->number = r;
}

static void evalStack(calc_number_t *number)
{
    calc_node_t ip = stack.back();
    stack.pop_back();
    const unsigned int prec = operator_list[ip.operation].prec;
    unsigned int last = ip.operation;

    while (!stack.empty()) {
        calc_node_t op = stack.back();
        last = op.operation;
        if (prec > operator_list[op.operation].prec) break;
        stack.pop_back();
        if (op.operation == RPN_OPERATOR_PARENT) continue;

        calc.prev = ip.number;
        run_operator(&ip, &op, &ip, op.operation);
        if (calc.is_nan) { flush_postfix(); return; }
    }
    if (ip.operation != RPN_OPERATOR_EQUAL && ip.operation != RPN_OPERATOR_PERCENT)
        stack.push_back(ip);

    calc.prev_operator = last;
    *number = ip.number;
}

int exec_infix2postfix(calc_number_t *number, unsigned int func)
{
    // a number entered with Exp can be shown in the usual form
    if (stack.empty() && func == RPN_OPERATOR_EQUAL)
        return calc.sci_in ? 1 : 0;

    percent_mode = func == RPN_OPERATOR_PERCENT;

    calc_node_t n;
    n.number = *number;
    n.base = calc.base;
    n.operation = func;
    stack.push_back(n);

    if (func == RPN_OPERATOR_NONE) return 0;
    if (func != RPN_OPERATOR_PARENT) {
        calc.last_operator = func;
        evalStack(number);
    }
    percent_mode = false;
    return 1;
}

void exec_change_infix(void)
{
    if (stack.empty()) return;
    const unsigned int op = stack.back().operation;
    if (op != RPN_OPERATOR_PARENT && op != RPN_OPERATOR_PERCENT && op != RPN_OPERATOR_EQUAL)
        stack.pop_back();
}

void exec_closeparent(calc_number_t *number)
{
    calc_node_t ip;
    ip.number = *number;
    ip.base = calc.base;
    while (!stack.empty()) {
        calc_node_t op = stack.back();
        stack.pop_back();
        if (op.operation == RPN_OPERATOR_PARENT) break;
        run_operator(&ip, &op, &ip, op.operation);
        if (calc.is_nan) { flush_postfix(); return; }
    }
    *number = ip.number;
}

int eval_parent_count(void)
{
    int n = 0;
    for (const calc_node_t &s : stack) n += s.operation == RPN_OPERATOR_PARENT;
    return n;
}

void flush_postfix(void)
{
    stack.clear();
    calc.prev_operator = calc.last_operator = 0;
}

void start_rpn_engine(void)
{
    stack.clear();
    percent_mode = false;
}
