/*
 * Port of winmain.c from ReactOS Calc (Copyright 2007-2017 Carlo Bramini) without Win32.
 * License: GNU LGPL 2.1 or later, same as the original file.
 *
 * The order of actions in core_command() follows DlgMainProc on purpose.
 * What the original sent through PostMessage is executed immediately.
 */
#include "backend.h"            // shared/engine/ (Ratpack) or tests/reactos-engine/ (double)
#include "conv_table.h"
#include "calc_core.h"
#include "tables.inc"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <iterator>
#include <string>
#include <vector>

calc_t calc;
extern "C" { int calc_fixes = 1; }

static int  flag_inv, flag_hyp, stat_open;
static int  function_result;    /* the display shows a function result, not a typed number */
static int  text_is_result;     /* the same for the current command: calc.code already has the value */
static char lcd[MAX_CALC_SIZE * 4 + 16];
static char paren_text[16];
static char error_text[64] = "Error";

static void core_command(int idc);
static void prepare_rpn_result(calc_number_t *rpn, char *buffer, int size, int base);
static bool shows_zero(void);
static void convert_text2number(calc_number_t *a);
static void display_rpn_result(calc_number_t *rpn);

/* ---------- what was calculated, as text: for the history and the expression line ----------
 *
 * Every value carries the text it came from; the calculation itself does not depend on it.
 */
struct expr_t {
    std::string text;
    int  prec    = ATOM;                /* of the last operator in the text */
    bool number  = false;               /* a plain number, nothing was calculated yet */
    bool grouped = false;               /* the user put it in parentheses (the outer ones are not in the text) */
    enum { ATOM = 9, MAX_LENGTH = 1000 };
};
static expr_t shown;                    /* where the number on the display comes from; empty: it is a plain number */
static std::string finished;            /* the calculation that "=" or an error has ended, for the expression line */
static bool entered;                    /* a number follows the last operator or "("; until then the display shows an older one */

struct log_entry_t {
    std::string   expression, result;
    calc_number_t number;
    unsigned int  base;
};
static std::deque<log_entry_t> history; /* the newest first */
enum { MAX_HISTORY = 100 };

static std::string number_text(const char *number);

/* The number was edited, or has another base or size. What "=" gave is still a result then: "(" does not multiply it */
static void looks_different(void)
{
    if (!finished.empty()) entered = false;
    finished.clear();
    shown = expr_t();
}

static expr_t shown_expression(void)
{
    if (!shown.text.empty()) return shown;
    expr_t e;
    e.text = number_text(calc.buffer);
    e.number = true;
    return e;
}

static std::string in_parentheses(const expr_t &e, bool needed)
{
    return e.grouped || needed ? "(" + e.text + ")" : e.text;
}

/* ---------- pending operations, as in the Windows XP calculator ----------
 *
 * The original decided "no new number was typed" by looking at the text buffer, so after ")", MR or
 * a lone 0 the next operator threw the pending one away: (1+2)+(3+4)+(5*6) gave 30, 10+0/7 gave 0.
 * Here the last command is remembered instead. The original code (shared/engine/rpn.cpp) is still used
 * when calc_fixes = 0. Unlike XP, standard mode has operator precedence and "x * y % =" is not squared.
 */
struct pending_t : calc_node_t {
    expr_t source;                      /* the text of the left operand */
};
static std::vector<pending_t> pending;
static int           op_pressed;        /* the last command was a binary operator */
static calc_number_t left_value;        /* what a percentage is taken of */
static calc_number_t repeat_value;      /* 5 + 3 = = : the operand and the operator to repeat */
static unsigned int  repeat_base;
static unsigned int  repeat_op;
static expr_t        repeat_source;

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

static std::string value_text(const calc_node_t &value)
{
    char buffer[MAX_CALC_SIZE];
    calc_number_t number = value.number;
    prepare_rpn_result(&number, buffer, sizeof(buffer), value.base);
    return number_text(buffer);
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

static void join(expr_t *right, const expr_t &left, unsigned int op, const calc_node_t &value)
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

/* The base has changed: the operands entered before are marked with the old one */
static void mark_base(void)
{
    const char *const name = calc.base == IDC_RADIO_HEX ? "[hex]" : calc.base == IDC_RADIO_OCT ? "[oct]"
                           : calc.base == IDC_RADIO_BIN ? "[bin]" : "[dec]";
    auto mark = [name](expr_t &e) {
        if (e.text.empty() || e.text.back() == ']') return;
        e.text = in_parentheses(e, e.prec < expr_t::ATOM || negative(e)) + name;
        e.prec = expr_t::ATOM;
        e.number = e.grouped = false;
    };
    for (pending_t &p : pending) mark(p.source);
    mark(repeat_source);
    looks_different();
}

static void pending_clear(void)
{
    pending.clear();
    entered = false;
    op_pressed = 0;
    repeat_op = 0;
    rpn_zero(&left_value);
}

static int pending_parens(void)
{
    int n = 0;
    for (const pending_t &p : pending) n += p.operation == RPN_OPERATOR_PARENT;
    return n;
}

/* Runs the pending operations of at least this precedence, up to the nearest "(" */
static void pending_run(pending_t *x, int min_prec)
{
    while (!pending.empty() && precedence(pending.back().operation) >= min_prec) {
        pending_t left = pending.back();
        pending.pop_back();
        rpn_copy(&repeat_value, &x->number);
        repeat_base = x->base;
        repeat_op = left.operation;
        repeat_source = x->source;
        if (!x->source.text.empty() && x->source.text.back() == '%') {      /* 55 - 19 % = = takes away 10.45 again, not 19% */
            repeat_source.text = value_text(*x);
            repeat_source.number = true;
        }
        run_operator(x, &left, x, left.operation);
        if (calc.is_nan) return;
        join(&x->source, left.source, left.operation, *x);
    }
}

static pending_t current_node(void)
{
    pending_t x;
    rpn_copy(&x.number, &calc.code);
    x.base = calc.base;
    x.source = shown_expression();
    return x;
}

/* The parentheses stay as they were typed, also around a lone number and around other parentheses */
static void group(expr_t *e)
{
    if (e->grouped) e->text = "(" + e->text + ")";
    e->grouped = true;
}

/* All that is pending, with this number after it */
static std::string line_with(const expr_t &number)
{
    std::string line;
    for (const pending_t &p : pending) line += p.operation == RPN_OPERATOR_PARENT ? "(" : left_text(p.source, p.operation);
    const bool first = pending.empty() || pending.back().operation == RPN_OPERATOR_PARENT;
    return line + in_parentheses(number, !first && negative(number));
}

/* C, or everything typed was deleted: the display shows 0, and it is not being typed, as in "0.0" */
static bool nothing_typed(void)
{
    return pending.empty() && shown.text.empty() && (calc.ptr == calc.buffer || function_result) && shows_zero();
}

const char *core_expression(void)
{
    static std::string line;
    if (calc.is_nan || !finished.empty() || nothing_typed())
        line = finished;
    else {
        line = line_with(entered || pending.empty() ? shown_expression() : expr_t());
        line.erase(line.find_last_not_of(' ') + 1);         /* 5 + */
    }
    return line.c_str();
}

static void add_to_history(const pending_t &x)
{
    if (x.source.number) return;                            /* "5 =" */
    char buffer[MAX_CALC_SIZE];
    log_entry_t entry;
    entry.number = x.number;
    entry.base = calc.base;
    prepare_rpn_result(&entry.number, buffer, sizeof(buffer), calc.base);
    if (calc.is_nan) return;                                /* "1 / 0 =" */
    entry.expression = in_parentheses(x.source, false);
    entry.result = number_text(buffer);
    history.push_front(entry);
    if (history.size() > MAX_HISTORY) history.pop_back();
}

static void percent_text(expr_t *e)
{
    e->text = in_parentheses(*e, negative(*e)) + "%";
    e->prec = expr_t::ATOM;
    e->number = e->grouped = false;
}

static void pending_percent(void)
{
    pending_t   x = current_node();
    calc_node_t left, hundred;
    const unsigned int op = !pending.empty() ? pending.back().operation : (unsigned int)RPN_OPERATOR_PARENT;

    hundred.base = left.base = calc.base;
    num_from_int(&hundred.number, 100);
    expr_t percent = x.source;
    percent_text(&percent);
    finished = line_with(percent);                          /* for an error */
    if (op == RPN_OPERATOR_MULT || op == RPN_OPERATOR_DIV) {
        /* 200 * 10 % is 20 at once. XP shows 20 too, but its "=" then gives 200 * 20 */
        run_operator(&x, &x, &hundred, RPN_OPERATOR_DIV);
        x.source = percent;
        pending_run(&x, precedence(op));
        repeat_op = 0;                                      /* 200 * 10 % = stays 20 */
    } else {
        /* 75 + 63 % shows 47.25, "=" adds it */
        rpn_copy(&left.number, op != RPN_OPERATOR_PARENT ? &pending.back().number : &left_value);
        run_operator(&x, &left, &x, RPN_OPERATOR_MULT);
        run_operator(&x, &x, &hundred, RPN_OPERATOR_DIV);
        x.source = op != RPN_OPERATOR_PARENT ? percent : expr_t();      /* of the last result: only the number is shown */
    }
    rpn_copy(&calc.code, &x.number);
    shown = x.source;
    if (!calc.is_nan) finished.clear();
}

static void pending_equal(void)
{
    pending_t x = current_node();
    if (!nothing_typed()) finished = line_with(x.source) + std::string(size_t(pending_parens()), ')') + " =";

    if (pending.empty()) {
        if (repeat_op) {
            calc_node_t b;
            rpn_copy(&b.number, &repeat_value);
            b.base = repeat_base;
            run_operator(&x, &x, &b, repeat_op);
            expr_t e = repeat_source;
            join(&e, x.source, repeat_op, x);
            x.source = e;
            finished = e.text + " =";
        }
    } else {
        while (!pending.empty() && !calc.is_nan) {
            pending_run(&x, 1);
            if (!pending.empty()) {                         /* "=" closes the parentheses */
                pending.pop_back();
                repeat_op = 0;
                group(&x.source);
            }
        }
    }
    add_to_history(x);
    shown = expr_t();
    rpn_copy(&calc.code, &x.number);
    rpn_copy(&left_value, &x.number);
    if (finished.empty()) entered = false;                  /* only "=", or 0 and "=": there is no number */
}

static void pending_operator(unsigned int op)
{
    pending_t x = current_node();

    if (op_pressed) {                                       /* 5 + * 3: the operator is replaced */
        x = pending.back();
        pending.pop_back();
    } else if (!entered && shows_zero())                    /* ( - 3: nobody has typed the 0 */
        x.source = expr_t();
    finished = line_with(x.source) + " " + sign(op);         /* for an error */
    pending_run(&x, precedence(op));
    if (calc.is_nan) return;
    x.operation = op;
    pending.push_back(x);
    finished.clear();
    entered = false;
    shown = expr_t();
    rpn_copy(&calc.code, &x.number);
}

static void pending_open(void)
{
    pending_t p;
    /* 2 ( 3 ) is 2 * (3), but not after "=" and not if the number was deleted */
    const bool multiply = entered && finished.empty() && calc.buffer[0];
    if (multiply) pending_operator(RPN_OPERATOR_MULT);
    if (calc.is_nan) return;
    if (multiply || op_pressed) rpn_zero(&calc.code);       /* 2 - ( - 3 ) is 2 - (0 - 3), not 2 - (2 - 3) */
    op_pressed = 0;
    finished.clear();
    p.operation = RPN_OPERATOR_PARENT;
    pending.push_back(p);
    entered = false;
}

static void pending_close(void)
{
    pending_t x = current_node();
    finished = line_with(x.source) + ")";                   /* for an error */
    pending_run(&x, 1);
    if (calc.is_nan) return;
    finished.clear();
    pending.pop_back();
    repeat_op = 0;                                          /* "=" must not repeat what was in the parentheses */
    group(&x.source);
    shown = x.source;
    rpn_copy(&calc.code, &x.number);
}

/* ---------- display ---------- */

/* out: at least sizeof(lcd) */
static void format_number(const char *number, char *out)
{
    char tmp[MAX_CALC_SIZE * 2 + 2];
    char *p, *dot;
    int  sep, group, left;

    snprintf(tmp, sizeof(tmp), "%s", number[0] ? number : "0");
    if (calc.base == IDC_RADIO_DEC && !calc.is_nan && !strchr(tmp, '.'))
        strcat(tmp, ".");

    sep   = calc.usesep && !calc.is_nan && (calc_fixes || (!calc.sci_in && !calc.sci_out));     /* XP groups 1,234.e+5, too */
    group = (calc.base == IDC_RADIO_HEX || calc.base == IDC_RADIO_BIN) ? 4 : 3;
    dot   = strchr(tmp, '.');       /* there is one before an exponent */
    if (!dot) dot = tmp + strlen(tmp);

    for (p = tmp; *p; p++) {
        if (p == dot) {
            out += sprintf(out, "%s", calc.sDecimal);
            continue;
        }
        *out++ = *p;
        left = (int)(dot - p) - 1;      /* digits between this one and the point */
        if (sep && left > 0 && left % group == 0 && *p != '-')
            out += sprintf(out, "%s", calc.base == IDC_RADIO_DEC ? calc.sThousand : " ");
    }
    *out = '\0';
}

static void update_lcd_display(void) { format_number(calc.buffer, lcd); }

/* As on the display, without a separator that no digit follows: 5 instead of 5. and 5e+3 instead of 5.e+3 */
static std::string number_text(const char *number)
{
    char out[sizeof(lcd)];
    format_number(number, out);
    std::string text = out;
    const size_t n = strlen(calc.sDecimal), dot = text.find(calc.sDecimal);
    if (dot != std::string::npos && (dot + n == text.size() || text[dot + n] == 'e')) text.erase(dot, n);
    return text;
}

static void update_parent_display(void)
{
    int n = calc_fixes ? pending_parens() : eval_parent_count();
    if (n) snprintf(paren_text, sizeof(paren_text), "(=%d", n);
    else   paren_text[0] = '\0';
}

static int digit_value(char c) { return c >= 'A' ? c - 'A' + 10 : c - '0'; }

/* Hex, Oct, Bin: whether the number typed so far stays within the chosen size with one more digit */
static bool digit_fits(void)
{
    unsigned long long max = ~0ULL, base = 16, v = 0;
    const char *p;

    if (calc.size == IDC_RADIO_DWORD) max = 0xFFFFFFFFULL;
    if (calc.size == IDC_RADIO_WORD)  max = 0xFFFF;
    if (calc.size == IDC_RADIO_BYTE)  max = 0xFF;
    if (calc.base == IDC_RADIO_OCT)   base = 8;
    if (calc.base == IDC_RADIO_BIN)   base = 2;
    for (p = calc.buffer; p < calc.ptr; p++) v = v * base + digit_value(*p);
    return v <= max / base;
}

/* The exponent is edited as text, as in XP: "1.5e+0", then the sign: "1.5e-0", then 3: "1.5e-3" */
static void edit_exponent(char key)                         /* a digit, '-' for the other sign, '\b' for Back */
{
    char *const sign = strchr(calc.buffer, 'e') + 1, *const digits = sign + 1;
    const size_t n = strlen(digits);

    if (key == '-')
        *sign = *sign == '-' ? '+' : '-';
    else if (key != '\b') {
        if (digits[0] == '0') digits[0] = key;
        else if (n < 4)       strcpy(digits + n, std::string(1, key).c_str());
    } else if (digits[0] == '0') {                          /* no exponent any more */
        sign[-1] = '\0';
        calc.sci_in = false;
    } else if (n > 1)
        digits[n - 1] = '\0';
    else
        strcpy(sign, "+0");
    update_lcd_display();
}

/* A number that is being typed, and the 0 before it */
static bool can_have_exponent(void)
{
    if (calc.sci_in || calc.is_nan || text_is_result) return false;
    return calc.buffer != calc.ptr || (!op_pressed && finished.empty() && shows_zero());
}

/* As in XP, a mode or memory key ends the typing: the next digit begins another number */
static void end_typing(void)
{
    if (!calc_fixes || calc.ptr == calc.buffer) return;
    convert_text2number(&calc.code);
    display_rpn_result(&calc.code);
}

static void build_operand(int idc)
{
    unsigned int i = 0;
    unsigned int n;
    char *end = calc.buffer + sizeof(calc.buffer);

    if (idc == IDC_BUTTON_DOT) {
        if (calc.buffer == calc.ptr) {
            *calc.ptr++ = '0';
            *calc.ptr++ = '.';
            *calc.ptr   = '\0';
            update_lcd_display();
            return;
        }
        if (strchr(calc.buffer, '.') != NULL)
            return;
    }
    if (idc != IDC_STATIC)
        while (idc != key2code[i].idc) i++;

    n = calc.ptr - calc.buffer;
    if (calc_fixes && calc.base != IDC_RADIO_DEC && !digit_fits()) return;
    if (idc == IDC_BUTTON_0 && n == 0) {
        strcpy(calc.buffer, "0");
        update_lcd_display();
        return;
    }
    switch (calc.base) {
    case IDC_RADIO_HEX: if (n >= 16) return; break;
    case IDC_RADIO_OCT: if (n >= 22) return; break;
    case IDC_RADIO_BIN: if (n >= 64) return; break;
    case IDC_RADIO_DEC:
        if (n >= SIZEOF(calc.buffer)-1)
            return;
        if (DEC_INPUT_LIMIT > 0 && !calc.sci_in) {
            /* as in XP: with the zeros after the point, but without the one before it */
            const char *p = calc.buffer + (calc.buffer[0] == '-');
            int digits = *p == '0' ? -1 : 0;
            for (; p < calc.ptr; p++) digits += *p != '.';
            if (digits >= DEC_INPUT_LIMIT && idc != IDC_BUTTON_DOT)
                return;
        }
        if (calc.sci_in) {
            if (calc_fixes && idc != IDC_STATIC) { edit_exponent(key2code[i].key); return; }
            if (idc != IDC_STATIC)
                calc.esp = (calc.esp * 10 + (key2code[i].key-'0')) % LOCAL_EXP_SIZE;
            if (!strchr(calc.buffer, '.'))
                *calc.ptr++ = '.';
            snprintf(calc.ptr, end - calc.ptr, "e%+d", calc.esp);
            update_lcd_display();
            return;
        }
        break;
    }
    *calc.ptr++ = key2code[i].key;
    *calc.ptr   = '\0';
    update_lcd_display();
}

static void prepare_rpn_result(calc_number_t *rpn, char *buffer, int size, int base)
{
    if (calc_fixes && base == IDC_RADIO_DEC && !num_is_finite(rpn))
        calc.is_nan = true;
    if (calc.is_nan) {
        rpn_zero(&calc.code);
        snprintf(buffer, size, "%s", error_text);
        return;
    }
    prepare_rpn_result_2(rpn, buffer, size, base);
}

static void set_rpn_result(calc_number_t *rpn)
{
    calc.sci_in = false;
    prepare_rpn_result(rpn, calc.buffer, SIZEOF(calc.buffer), calc.base);
    calc.ptr = calc.buffer + strlen(calc.buffer);
    update_lcd_display();
    update_parent_display();
}

static void display_rpn_result(calc_number_t *rpn)
{
    set_rpn_result(rpn);
    calc.ptr = calc.buffer;
}

/* The display shows 0: "0.", "0", "0.e+0", or "" when Back has deleted everything. The original knew only the first two
 * and went on with an older number after the others: 5 + 2 Back = gave 10 */
static bool shows_zero(void)
{
    if (calc_fixes) return !strpbrk(calc.buffer, "123456789ABCDEF");
    return !strcmp(calc.buffer, "0.") || !strcmp(calc.buffer, "0");
}

static void convert_text2number(calc_number_t *a)
{
    if (calc.buffer == calc.ptr) {
        if (shows_zero())
            rpn_zero(a);
        else
            rpn_copy(a, &calc.code);
        return;
    }
    /* The original parsed the displayed text and lost the digits not shown */
    if (calc_fixes && text_is_result) {
        rpn_copy(a, &calc.code);
        return;
    }
    rpn_zero(a);
    convert_text2number_2(a);
}

static bool is_bit(int idc) { return idc >= IDC_BIT_FIRST && idc < IDC_BIT_FIRST + 64; }

int core_bits(unsigned long long *bits)
{
    calc_number_t n;
    *bits = 0;
    if (calc.is_nan) return 0;
    text_is_result = function_result;                   /* as at the beginning of a command */
    convert_text2number(&n);
    const bool fits = !calc.is_nan && num_to_bits(&n, bits);
    calc.is_nan = false;                                /* 99e+9999 is too large, but that is up to the next command */
    if (!fits) return 0;
    if (calc.base == IDC_RADIO_DEC) return 64;
    return calc.size == IDC_RADIO_BYTE ? 8 : calc.size == IDC_RADIO_WORD ? 16 : calc.size == IDC_RADIO_DWORD ? 32 : 64;
}

/* As if the number with this bit changed was typed in place of the one on the display */
static void flip_bit(int n)
{
    unsigned long long bits = 0;
    convert_text2number(&calc.code);
    num_to_bits(&calc.code, &bits);
    const bool negative = calc.buffer[0] == '-' && bits >> 63;          /* -0.5 is 0 */
    num_from_bits(&calc.code, bits ^ 1ULL << n, negative);
    shown = expr_t();
    display_rpn_result(&calc.code);
}

/* ---------- memory and modes ---------- */

/* Hex, Oct, Bin: the number may not fit the chosen size: Not, x^2, or a number stored in a larger one */
static void cut_to_size(void)
{
    if (calc_fixes && calc.base != IDC_RADIO_DEC && !calc.is_nan) apply_int_mask(&calc.code);
}

/* The memory as the current number base shows it (the original does not convert it). It stays as it is: 1.5 MS Hex MR Dec MR */
static calc_number_t memory_number(void)
{
    calc_number_t n = calc.memory.number;
    if (calc_fixes) num_change_base(&n, calc.memory.base, calc.base);
    return n;
}

static void run_mem_op(calc_number_t *c, unsigned int op)
{
    calc_node_t cn;
    cn.number = *c;
    cn.base = calc.base;
    if (calc_fixes && (cn.base == IDC_RADIO_DEC) != (calc.memory.base == IDC_RADIO_DEC)) {     /* with the fraction, as in XP: 1.5 MS Hex 1 M+ Dec MR is 2.5 */
        num_change_base(&cn.number, cn.base, IDC_RADIO_DEC);
        num_change_base(&calc.memory.number, calc.memory.base, IDC_RADIO_DEC);
        cn.base = calc.memory.base = IDC_RADIO_DEC;
    }
    run_operator(&calc.memory, &calc.memory, &cn, op);
    if (calc_fixes) calc.memory.base = cn.base;
    calc.is_memory = !calc_fixes || !rpn_is_zero(&calc.memory.number);
}
static void run_mp(calc_number_t *c) { run_mem_op(c, RPN_OPERATOR_ADD); }
static void run_mm(calc_number_t *c) { run_mem_op(c, RPN_OPERATOR_SUB); }

static void run_ms(calc_number_t *c)
{
    rpn_copy(&calc.memory.number, c);
    calc.memory.base = calc.base;
    calc.is_memory = !rpn_is_zero(&calc.memory.number);
}

static void run_mw(calc_number_t *c)
{
    calc_number_t tmp = memory_number();
    rpn_copy(&calc.memory.number, c);
    calc.memory.base = calc.base;
    if (calc.is_memory || calc_fixes)                       /* an empty memory is 0 */
        rpn_copy(c, &tmp);
    calc.is_memory = !rpn_is_zero(&calc.memory.number);
}

static void run_fe(calc_number_t *c) { (void)c; calc.sci_out = !calc.sci_out; }

static void run_canc(calc_number_t *c)
{
    pending_clear();
    flush_postfix();
    rpn_zero(c);
    calc.sci_out = false;
    flag_inv = flag_hyp = 0;
}

/* c is always &calc.code here */
static void run_rpar(calc_number_t *c) { if (calc_fixes) pending_close(); else exec_closeparent(c); }
static void run_lpar(calc_number_t *c) { if (calc_fixes) pending_open(); else exec_infix2postfix(c, RPN_OPERATOR_PARENT); }

/* ---------- statistics ---------- */

static void run_dat_sta(calc_number_t *a)
{
    statistic_t *s = new statistic_t, *p = calc.stat;

    rpn_copy(&s->num, a);
    s->base = calc.base;
    s->next = NULL;
    if (p == NULL)
        calc.stat = s;
    else {
        while (p->next != NULL) p = (statistic_t *)p->next;
        p->next = s;
    }
}

static statistic_t *stat_item(int n)
{
    statistic_t *p = calc.stat;
    while (p != NULL && n-- > 0) p = (statistic_t *)p->next;
    return p;
}

int calc_stat_count(void)
{
    int n = 0;
    statistic_t *p;
    for (p = calc.stat; p != NULL; p = (statistic_t *)p->next) n++;
    return n;
}

void core_stat_clear(void)
{
    while (calc.stat != NULL) {
        statistic_t *s = calc.stat;
        calc.stat = (statistic_t *)s->next;
        delete s;
    }
}

void core_stat_delete(int n)
{
    statistic_t *s = stat_item(n);
    if (s == NULL) return;
    if (n == 0) calc.stat = (statistic_t *)s->next;
    else        stat_item(n - 1)->next = s->next;
    delete s;
}

void core_stat_text(int n, char *dst, int size)
{
    statistic_t *s = stat_item(n);
    dst[0] = '\0';
    if (s != NULL) prepare_rpn_result_2(&s->num, dst, size, s->base);
}

/* A number from elsewhere takes the place of the one on the display, as if it had been typed */
static void number_loaded(void)
{
    op_pressed = 0;
    entered = true;
    finished.clear();
    shown = expr_t();
}

void core_stat_load(int n)
{
    statistic_t *p = stat_item(n);
    if (p == NULL) return;
    rpn_copy(&calc.code, &p->num);
    num_change_base(&calc.code, p->base, calc.base);
    calc.is_nan = false;
    cut_to_size();
    number_loaded();
    display_rpn_result(&calc.code);
}

/* ---------- history ---------- */

int         core_history_count(void)           { return (int)history.size(); }
const char *core_history_expression(int n)     { return history[n].expression.c_str(); }
const char *core_history_result(int n)         { return history[n].result.c_str(); }
int         core_history_base(int n)           { return (int)history[n].base; }
void        core_history_clear(void)           { history.clear(); }

void core_constant(const char *symbol, const char *value)
{
    if (!core_enabled(IDC_BUTTON_PI) || calc.is_nan) return;
    if (value) {
        calc.ptr = calc.buffer + snprintf(calc.buffer, sizeof(calc.buffer), "%s", value);
        text_is_result = 0;
        convert_text2number(&calc.code);
    } else
        rpn_pi(&calc.code);
    number_loaded();
    shown.text = symbol;
    display_rpn_result(&calc.code);
}

void core_history_load(int n)
{
    if (n < 0 || n >= core_history_count()) return;
    if (calc.is_nan) core_command(IDC_BUTTON_CANC);
    rpn_copy(&calc.code, &history[n].number);
    num_change_base(&calc.code, history[n].base, calc.base);
    cut_to_size();
    number_loaded();
    display_rpn_result(&calc.code);
}

void core_stat_open(int open)
{
    stat_open = open;
    if (!open) core_stat_clear();
}
int core_stat_is_open(void) { return stat_open; }

/* ---------- pasting ---------- */

/* Without spaces and other marks between the digits, and with the ASCII signs */
static std::string plain_text(const std::string &text)
{
    const std::string decimal = calc.sDecimal, group = calc.sThousand;
    const struct { std::string from, to; } marks[] = {
        { decimal, decimal == "," ? "," : "." }, { group, group == "," || group == "." ? group : "" },
        { " ", "" }, { "\t", "" }, { "\r", "" }, { "\n", "" }, { "\v", "" }, { "\f", "" },
        { "\xC2\xA0", "" }, { "\xE2\x80\xAF", "" }, { "\xE2\x80\x89", "" },                          /* no-break and thin spaces */
        { "\xE2\x88\x92", "-" }, { "\xE2\x80\x93", "-" }, { "\xC3\x97", "*" }, { "\xC3\xB7", "/" },    /* minus, dash, times, divided by */
        { ":e", "e" }, { ":E", "e" },
    };
    std::string plain;
    for (size_t i = 0; i < text.size(); ) {
        const auto *m = std::find_if(std::begin(marks), std::end(marks),
                                     [&](const auto &m) { return !m.from.empty() && text.compare(i, m.from.size(), m.from) == 0; });
        if (m == std::end(marks)) { plain += text[i++]; continue; }
        plain += m->to;
        i += m->from.size();
    }
    return plain;
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

/* The place of the decimal separator, npos: there is none. The others only group the digits: 1,234.5  1.234,5  1,234,567;
 * 1,234 is a thousand where the system writes it so */
static size_t decimal_separator(const std::string &digits)
{
    const size_t last = digits.find_last_of(".,"), first = digits.find_first_of(".,");
    if (last == std::string::npos) return last;
    if (digits[first] != digits[last]) return last;
    bool groups = first >= 1 && first <= 3 && digits[0] != '0' && (first != last || calc.sThousand == digits.substr(last, 1));
    for (size_t i = first; groups && i < digits.size(); i += 4) groups = digits[i] == digits[last];
    return groups && (digits.size() - first) % 4 == 0 ? std::string::npos : first;
}

/* A decimal number at *text, as it would be typed: "-1 234,5e-7" is "-1234.5e-7". Empty: there is none, else *text is moved */
static std::string read_number(const char **text, bool may_have_sign)
{
    const char *p = *text;
    const bool minus = may_have_sign && *p == '-';
    std::string digits, whole, fraction, exponent;

    if (may_have_sign && (*p == '-' || *p == '+')) p++;
    while (is_digit(*p) || *p == '.' || *p == ',') digits += *p++;
    if (digits.find_first_of("0123456789") == std::string::npos) return "";
    const size_t point = decimal_separator(digits);
    for (size_t i = 0; i < digits.size(); i++) if (is_digit(digits[i])) (i < point ? whole : fraction) += digits[i];
    whole.erase(0, whole.find_first_not_of('0'));

    if (*p && strchr("eExX", *p)) {                         /* X is the key of Exp */
        const char *e = p + 1;
        const char sign = *e == '-' ? '-' : '+';
        if (*e == '-' || *e == '+') e++;
        if (is_digit(*e)) {
            while (*e == '0' && is_digit(e[1])) e++;
            exponent = std::string("e") + sign;
            while (is_digit(*e)) exponent += *e++;
            p = e;
        }
    }
    *text = p;
    std::string number = whole.empty() ? "0" : whole;
    if (point != std::string::npos) number += "." + fraction;
    if (minus && number != "0") number.insert(0, "-");
    return number + (point == std::string::npos && !exponent.empty() ? "." : "") + exponent;
}

/* As if this number was typed; but there may be more digits than one can type */
static void type_number(const std::string &number)
{
    core_command(IDC_BUTTON_0);
    if (calc.is_nan || number == "0" || number.size() >= sizeof(calc.buffer)) return;
    strcpy(calc.buffer, number.c_str());
    const size_t e = number.find('e'), mantissa = e == std::string::npos ? number.size() : e;
    calc.ptr = calc.buffer + mantissa;
    calc.sci_in = mantissa != number.size();
    update_lcd_display();
    size_t digits = 0;
    for (size_t i = number.find_first_of("123456789"); i < mantissa; i++) digits += is_digit(number[i]);
    if (digits > DEC_INPUT_LIMIT || number.size() - mantissa > 6) end_typing();
}

static bool is_operator(int idc)
{
    for (int code : operator_codes) if (code == idc) return idc != IDC_BUTTON_EQU && idc != IDC_BUTTON_PERCENT;
    return idc == IDC_BUTTON_LEFTPAR;
}

/* Numbers, and between them what the keyboard would do: "2 + 3 =". Also the sequences of XP: ":m" is MS, "2:e5" is 2e5 */
void core_paste(const char *text, int (*exists)(int, void *), void *ctx)
{
    static const struct { char ch; int idc; } special[] = {
        { 'C', IDC_BUTTON_MC }, { 'M', IDC_BUTTON_MS }, { 'P', IDC_BUTTON_MP }, { 'Q', IDC_BUTTON_CANC }, { 'R', IDC_BUTTON_MR },
    };
    const std::string all = plain_text(text);
    if (all.empty()) return;
    core_command(IDC_BUTTON_CE);
    bool operand = true;                                    /* a number is expected: "-" is its sign */
    const std::clock_t start = std::clock();
    for (const char *p = all.c_str(); *p; ) {
        if (std::clock() - start > 3 * CLOCKS_PER_SEC) {    /* a log full of dates, 7/7/7/... thousands of times: this is no calculation */
            calc.is_nan = true;
            display_rpn_result(&calc.code);
            core_command(IDC_BUTTON_EQU);                   /* forgets what is pending */
            return;
        }
        const std::string number = calc.base == IDC_RADIO_DEC ? read_number(&p, operand) : "";
        operand = false;
        if (!number.empty()) { type_number(number); continue; }
        const char ch = *p++;
        auto upper = [](char c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; };
        int idc = 0;
        if (ch == ':') {                                    /* "Total: 5" is 5 */
            for (const auto &s : special) if (s.ch == upper(*p)) idc = s.idc;
            if (idc) p++;
        } else
            idc = ch == '\\' ? (int)IDC_BUTTON_DAT : core_key((unsigned char)upper(ch), 0, 0, exists, ctx);
        if (idc && core_press(idc)) operand = is_operator(idc);
    }
}

/* ---------- unit conversion ---------- */

static calc_number_t formula_arg;       /* exact value for $ */

/* Runs one command of the formula. Returns a pointer to the rest. */
static const char *sequence_step(const char *ptr)
{
    const char ch = *ptr++;

    if (ch == '$') {
        strcpy(calc.buffer, calc.source);
        calc.ptr = calc.buffer + strlen(calc.buffer);
        if (calc_fixes) {
            rpn_copy(&calc.code, &formula_arg);
            number_loaded();
            function_result = 1;
        }
        return ptr;
    }
    core_command(core_key(ch, 0, 0, [](int, void *) { return 1; }, NULL));
    return ptr;
}

static void run_formula(const char *formula)
{
    char        str[128];
    const char *p = str;

    snprintf(str, sizeof(str), "(%s)", formula);
    text_is_result = function_result;
    convert_text2number(&formula_arg);
    snprintf(calc.source, sizeof(calc.source), "%s", calc.buffer[0] ? calc.buffer : "0");
    calc.ptr = calc.buffer;
    calc.buffer[0] = '\0';
    while (*p && !calc.is_nan) p = sequence_step(p);
}

void core_convert(int category, int from, int to)
{
    if (from == to) return;
    if (calc.is_nan) {
        if (!calc_fixes) {          /* the original silently clears the buffer */
            calc.ptr = calc.buffer;
            calc.buffer[0] = '\0';
        }
        return;
    }
    const std::string line = core_expression();
    run_formula(conv_table[category].items[from].formula_from);
    run_formula(conv_table[category].items[to].formula_to);
    number_loaded();                    /* the formula does not matter */
    if (calc.is_nan) finished = line;
}

/* ---------- commands ---------- */

static int get_modifiers(void)
{
    return (flag_inv ? MODIFIER_INV : 0) | (flag_hyp ? MODIFIER_HYP : 0);
}

static void run_binary(int idc)
{
    unsigned int x = 0;

    if (calc.is_nan) return;
    if (flag_inv) {
        int sim = 0;
        if (idc == IDC_BUTTON_LSH) sim = IDC_BUTTON_RSH;
        if (idc == IDC_BUTTON_XeY) sim = IDC_BUTTON_XrY;
        if (sim) {
            flag_inv = 0;
            run_binary(sim);
            return;
        }
    }
    while (idc != operator_codes[x]) x++;

    convert_text2number(&calc.code);
    if (calc_fixes) {
        if (x == RPN_OPERATOR_PERCENT)    pending_percent();
        else if (x == RPN_OPERATOR_EQUAL) pending_equal();
        else                              pending_operator(x);
        cut_to_size();                                      /* FFFFF + Byte -: the first number stays as it is */
        display_rpn_result(&calc.code);
        op_pressed = x != RPN_OPERATOR_PERCENT && x != RPN_OPERATOR_EQUAL;
        return;
    }
    if (calc.ptr == calc.buffer) {
        if (calc.last_operator != x) {
            if (x != RPN_OPERATOR_EQUAL)
                exec_change_infix();
        } else if (x == RPN_OPERATOR_EQUAL) {
            exec_infix2postfix(&calc.code, calc.prev_operator);
            rpn_copy(&calc.code, &calc.prev);
        } else
            return;
    }
    if (exec_infix2postfix(&calc.code, x))
        display_rpn_result(&calc.code);
}

/* The text of a function; its operand is the text of the number on the display */
static void function_text(int idc, int modifiers)
{
    static const struct { int idc; const char *name[4]; } names[] = {      /* direct, Inv, Hyp, Inv Hyp */
        { IDC_BUTTON_SIN,  { "sin",  "asin",  "sinh", "asinh" } },
        { IDC_BUTTON_COS,  { "cos",  "acos",  "cosh", "acosh" } },
        { IDC_BUTTON_TAN,  { "tan",  "atan",  "tanh", "atanh" } },
        { IDC_BUTTON_INT,  { "int",  "frac" } },
        { IDC_BUTTON_RX,   { "1/" } },
        { IDC_BUTTON_NOT,  { "not" } },
        { IDC_BUTTON_Xe2,  { "sqr",  "sqrt" } },
        { IDC_BUTTON_Xe3,  { "cube", "cbrt" } },
        { IDC_BUTTON_SQRT, { "sqrt" } },
        { IDC_BUTTON_LN,   { "ln",   "e^" } },
        { IDC_BUTTON_LOG,  { "log",  "10^" } },
        { IDC_BUTTON_NF,   { "fact" } },
        { IDC_BUTTON_DMS,  { "dms",  "degrees" } },
    };
    expr_t e = shown_expression();
    switch (idc) {
    case IDC_BUTTON_FE: case IDC_BUTTON_DAT: case IDC_BUTTON_MP:            /* the number stays the same */
    case IDC_BUTTON_LEFTPAR: case IDC_BUTTON_RIGHTPAR:                      /* done by pending_close */
        return;
    case IDC_BUTTON_MS:
        if (modifiers & MODIFIER_INV) number_loaded();                      /* exchanged with the memory */
        return;
    case IDC_BUTTON_PI:
        shown = expr_t();
        shown.text = modifiers & MODIFIER_INV ? "2\xCF\x80" : "\xCF\x80";
        return;
    }
    shown = expr_t();
    for (const auto &n : names)
        if (n.idc == idc) {
            shown.text = n.name[modifiers];
            const bool angle = (idc == IDC_BUTTON_SIN || idc == IDC_BUTTON_COS || idc == IDC_BUTTON_TAN) && !(modifiers & MODIFIER_HYP);
            if (angle && calc.degr == IDC_RADIO_RAD)  shown.text += " rad";
            if (angle && calc.degr == IDC_RADIO_GRAD) shown.text += " grad";
            shown.text += "(" + e.text + ")";
            if (shown.text.size() > expr_t::MAX_LENGTH) shown = expr_t();
        }
}

static void run_function(int idc)
{
    const function_table_t *f = NULL;
    rpn_callback1 cb = NULL;
    unsigned int  x;

    for (x = 0; x < SIZEOF(function_table); x++)
        if (idc == function_table[x].idc) { f = &function_table[x]; break; }
    if (!f || (calc.is_nan && f->check_nan)) return;
    if (calc_fixes && calc.is_nan && idc != IDC_BUTTON_CANC) return;     /* as in XP: only C or CE clears an error */
    calc.is_nan = false;

    switch (get_modifiers() & f->range) {
    case 0:                         cb = f->direct;  break;
    case MODIFIER_INV:              cb = f->inverse; break;
    case MODIFIER_HYP:              cb = f->hyperb;  break;
    case MODIFIER_INV|MODIFIER_HYP: cb = f->inv_hyp; break;
    }
    if (cb == NULL) return;

    convert_text2number(&calc.code);
    if (calc_fixes) function_text(idc, get_modifiers() & f->range);
    cb(&calc.code);
    cut_to_size();
    set_rpn_result(&calc.code);
    if (calc.is_nan && finished.empty() && !shown.text.empty()) finished = line_with(shown);
    if (f->range & NO_CHAIN)     calc.ptr = calc.buffer;
    else                         function_result = 1;
    if (f->range & MODIFIER_INV) flag_inv = 0;
    if (f->range & MODIFIER_HYP) flag_hyp = 0;
}

static void run_back(void)
{
    if (calc.is_nan) return;
    if (calc_fixes && text_is_result) return;   /* as in XP: Back edits typed numbers only */
    if (calc.sci_in && calc_fixes)
        edit_exponent('\b');
    else if (calc.sci_in) {
        if (calc.esp == 0) {
            char *e = strchr(calc.ptr, 'e');
            calc.sci_in = false;
            if (e) *e = '\0';
            update_lcd_display();
        } else {
            calc.esp /= 10;
            build_operand(IDC_STATIC);
        }
    } else if (calc.ptr != calc.buffer) {
        *--calc.ptr = '\0';
        if (!strcmp(calc.buffer, "-") || !strcmp(calc.buffer, "-0") || !strcmp(calc.buffer, "0")) {
            calc.ptr = calc.buffer;
            calc.buffer[0] = '\0';
        }
        update_lcd_display();
    }
}

static void run_sign(void)
{
    if (calc.sci_in && calc_fixes) { edit_exponent('-'); return; }
    if (calc.sci_in) {
        calc.esp = 0 - calc.esp;
        build_operand(IDC_STATIC);
        return;
    }
    if (calc.is_nan || calc.buffer[0] == '\0') return;
    if (calc_fixes && calc.base != IDC_RADIO_DEC) {     /* two's complement, as in XP */
        convert_text2number(&calc.code);
        rpn_sign(&calc.code);
        apply_int_mask(&calc.code);
        set_rpn_result(&calc.code);
        function_result = 1;
        return;
    }

    if (calc.buffer[0] == '-') {
        memmove(calc.buffer, calc.buffer+1, sizeof(calc.buffer)-1);
        if (calc.buffer != calc.ptr) calc.ptr--;
    } else {
        if (calc.buffer[0] == '0' && calc.buffer[1] != '.') return;
        memmove(calc.buffer+1, calc.buffer, sizeof(calc.buffer)-1);
        calc.buffer[sizeof(calc.buffer)-1] = '\0';
        calc.buffer[0] = '-';
        if (calc.buffer != calc.ptr && calc.ptr < calc.buffer + sizeof(calc.buffer) - 1)
            calc.ptr++;
    }
    if (calc.buffer == calc.ptr || text_is_result) {
        rpn_sign(&calc.code);
        function_result = text_is_result;
    }
    update_lcd_display();
}

static void core_command(int idc)
{
    const int   after_function = text_is_result = function_result;
    const char *old_ptr = calc.ptr;
    char        old_text[MAX_CALC_SIZE];
    const expr_t old_shown = shown;
    const std::string old_line = core_expression();

    /* a key that does nothing leaves no trace: 5 + ) - 3 and 5 + Exp - 3 are 5 - 3; 0 has no sign */
    if (calc_fixes && idc == IDC_BUTTON_RIGHTPAR && !pending_parens()) { end_typing(); return; }
    if (calc_fixes && idc == IDC_BUTTON_EXP && !can_have_exponent()) return;
    if (calc_fixes && idc == IDC_BUTTON_SIGN && (calc.ptr == calc.buffer || text_is_result) && shows_zero()) return;
    function_result = 0;
    strcpy(old_text, calc.buffer);
    switch (idc) {
    /* these do not touch the number: the next operator still replaces the previous one */
    case IDC_CHECK_INV: case IDC_CHECK_HYP: case IDC_BUTTON_FE: case IDC_BUTTON_BACK:
    case IDC_RADIO_DEC: case IDC_RADIO_HEX: case IDC_RADIO_OCT: case IDC_RADIO_BIN:
    case IDC_RADIO_DEG: case IDC_RADIO_RAD: case IDC_RADIO_GRAD:
    case IDC_RADIO_QWORD: case IDC_RADIO_DWORD: case IDC_RADIO_WORD: case IDC_RADIO_BYTE:
    case IDC_BUTTON_MC: case IDC_BUTTON_MS: case IDC_BUTTON_MP:
    /* run_binary and pending_open need to know */
    case IDC_BUTTON_LEFTPAR:
    case IDC_BUTTON_ADD: case IDC_BUTTON_SUB: case IDC_BUTTON_MULT: case IDC_BUTTON_DIV: case IDC_BUTTON_MOD:
    case IDC_BUTTON_AND: case IDC_BUTTON_OR:  case IDC_BUTTON_XOR:  case IDC_BUTTON_LSH: case IDC_BUTTON_RSH:
    case IDC_BUTTON_XeY: case IDC_BUTTON_XrY:
        break;
    default:
        op_pressed = 0;
        entered = true;
        finished.clear();
    }

    switch (idc) {
    case IDC_CHECK_INV: flag_inv = !flag_inv; if (!calc.is_nan) end_typing(); break;
    case IDC_CHECK_HYP: flag_hyp = !flag_hyp; if (!calc.is_nan) end_typing(); break;

    case IDC_BUTTON_CE: {
        calc_number_t tmp;
        if (calc_fixes && calc.is_nan) { run_function(IDC_BUTTON_CANC); break; }    /* the same as C after an error */
        rpn_zero(&tmp);
        shown = expr_t();
        display_rpn_result(&tmp);
        if (calc_fixes) { calc.buffer[0] = '\0'; update_lcd_display(); }   /* as if Back had deleted it: 0. also with F-E */
        entered = !pending.empty();                         /* otherwise it is the same as C */
        break;
    }
    case IDC_RADIO_DEC: case IDC_RADIO_HEX: case IDC_RADIO_OCT: case IDC_RADIO_BIN:
        if (!calc_fixes) calc.is_nan = false;           /* the display went on saying "Error" */
        if ((int)calc.base != idc) {
            calc.is_nan = false;
            convert_text2number(&calc.code);
            convert_real_integer(idc);
            mark_base();
            calc.base = idc;
            display_rpn_result(&calc.code);
        } else
            end_typing();
        break;
    case IDC_RADIO_DEG: case IDC_RADIO_RAD: case IDC_RADIO_GRAD:
        calc.degr = idc;
        if (!calc_fixes) calc.is_nan = false;           /* here too */
        end_typing();
        break;
    case IDC_RADIO_QWORD: case IDC_RADIO_DWORD: case IDC_RADIO_WORD: case IDC_RADIO_BYTE:
        calc.size = idc;
        calc.is_nan = false;
        convert_text2number(&calc.code);
        apply_int_mask(&calc.code);
        display_rpn_result(&calc.code);
        if (strcmp(old_text, calc.buffer)) looks_different();
        break;

    case IDC_BUTTON_0: case IDC_BUTTON_1: case IDC_BUTTON_2: case IDC_BUTTON_3:
    case IDC_BUTTON_4: case IDC_BUTTON_5: case IDC_BUTTON_6: case IDC_BUTTON_7:
    case IDC_BUTTON_8: case IDC_BUTTON_9: case IDC_BUTTON_DOT:
    case IDC_BUTTON_A: case IDC_BUTTON_B: case IDC_BUTTON_C:
    case IDC_BUTTON_D: case IDC_BUTTON_E: case IDC_BUTTON_F:
        if (calc.is_nan) break;
        shown = expr_t();
        if (calc_fixes && after_function) calc.ptr = calc.buffer;       /* 9 sqrt 5: a new number, not "35" as in the original */
        build_operand(idc);
        return;                                             /* also after 9 sqrt 3: this 3 is not the result any more */

    case IDC_BUTTON_PERCENT: case IDC_BUTTON_ADD: case IDC_BUTTON_SUB:
    case IDC_BUTTON_MULT: case IDC_BUTTON_DIV: case IDC_BUTTON_MOD:
    case IDC_BUTTON_AND: case IDC_BUTTON_OR: case IDC_BUTTON_XOR:
    case IDC_BUTTON_LSH: case IDC_BUTTON_RSH: case IDC_BUTTON_EQU:
    case IDC_BUTTON_XeY: case IDC_BUTTON_XrY:
        run_binary(idc);
        break;

    case IDC_BUTTON_BACK: run_back(); break;
    case IDC_BUTTON_SIGN:
        run_sign();
        if (!strcmp(old_text, calc.buffer)) break;
        looks_different();
        if (!old_shown.text.empty()) shown.text = "negate(" + old_shown.text + ")";
        break;
    case IDC_BUTTON_MC:
        rpn_zero(&calc.memory.number);
        calc.is_memory = false;
        end_typing();
        break;
    case IDC_BUTTON_MR:
        if (calc_fixes && calc.is_nan) break;           /* only C or CE clears an error */
        if (calc.is_memory || calc_fixes) {             /* an empty memory is 0, as in XP */
            calc.is_nan = false;
            calc.code = memory_number();
            cut_to_size();
            shown = expr_t();
            display_rpn_result(&calc.code);
        }
        break;
    case IDC_BUTTON_EXP:
        if (calc_fixes && calc.buffer == calc.ptr) calc.ptr = strcpy(calc.buffer, "0") + 1;
        if (!calc_fixes && (calc.sci_in || calc.is_nan || calc.buffer == calc.ptr)) break;
        calc.sci_in = true;
        calc.esp = 0;
        build_operand(IDC_STATIC);
        looks_different();
        break;
    default:
        if (is_bit(idc)) flip_bit(idc - IDC_BIT_FIRST);
        else             run_function(idc);
        break;
    }
    if (calc.is_nan && calc_fixes) {                    /* nothing goes on after an error: 5 + 0 ln, Hex, 3 = */
        if (finished.empty()) finished = old_line;
        pending_clear();
        update_parent_display();
    }
    /* the command left the display alone (Rad, MC, repeated =): it still shows a result */
    if (after_function && calc.ptr == old_ptr && !strcmp(old_text, calc.buffer))
        function_result = 1;
}

/* ---------- public interface ---------- */

static unsigned base_mask(void)
{
    switch (calc.base) {
    case IDC_RADIO_HEX: return BITMASK_HEX_MASK;
    case IDC_RADIO_OCT: return BITMASK_OCT_MASK;
    case IDC_RADIO_BIN: return BITMASK_BIN_MASK;
    default:            return BITMASK_DEC_MASK;
    }
}

int core_enabled(int idc)
{
    unsigned int x;
    int result = 1;
    unsigned long long bits;
    if (is_bit(idc)) return idc - IDC_BIT_FIRST < core_bits(&bits);
    /* if a button is in the table twice, the last entry wins */
    for (x = 0; x < SIZEOF(key2code); x++)
        if (key2code[x].idc == idc)
            result = (key2code[x].mask & BITMASK_IS_STATS) ? stat_open
                                                           : !!(key2code[x].mask & base_mask());
    return result;
}

int core_visible(int idc)
{
    unsigned int x;
    for (x = 0; x < SIZEOF(radio_setup); x++)
        if (radio_setup[x].idc == idc)
            return !!(radio_setup[x].mask & base_mask());
    return 1;
}

int core_checked(int idc)
{
    if (idc == IDC_CHECK_INV) return flag_inv;
    if (idc == IDC_CHECK_HYP) return flag_hyp;
    return idc == (int)calc.base || idc == (int)calc.size || idc == (int)calc.degr;
}

int core_color(int idc)
{
    unsigned int x;
    if (idc == IDC_BUTTON_RX && calc.layout != CALC_LAYOUT_SCIENTIFIC)
        return CALC_CLR_BLUE;
    for (x = 0; x < SIZEOF(key2code); x++)
        if (key2code[x].idc == idc) return key2code[x].col;
    return -1;
}

int core_press(int idc)
{
    if (!core_enabled(idc) || !core_visible(idc)) return 0;
    core_command(idc);
    return 1;
}

int core_key(int ch, int key, int ctrl, int (*exists)(int, void *), void *ctx)
{
    unsigned int x;

    for (x = 0; x < SIZEOF(key2code); x++) {
        const key3code_t *k = &key2code[x];
        int hit;
        if (k->mask & BITMASK_IS_ASCII)
            hit = (k->mask & BITMASK_IS_CTRL ? ctrl - 'A' + 1 : ch) == k->key;
        else
            hit = key == k->key;
        if (hit && exists(k->idc, ctx)) return k->idc;
    }
    if (calc.layout == CALC_LAYOUT_SCIENTIFIC) {
        const key2code_t *k = (calc.base == IDC_RADIO_DEC) ? key2code_base10 : key2code_base16;
        x = (calc.base == IDC_RADIO_DEC) ? SIZEOF(key2code_base10) : SIZEOF(key2code_base16);
        for (; x--; k++)
            if (k->key == key) return k->idc;
    }
    return 0;
}

const char *core_display(void) { return lcd; }
const char *core_paren(void)   { return paren_text; }
const char *core_memory(void)  { return calc.is_memory ? "M" : ""; }
int  core_layout(void)         { return calc.layout; }
int  core_grouping(void)       { return calc.usesep; }

void core_copy_text(char *dst, int size)
{
    snprintf(dst, size, "%s", lcd);
    /* without the separator at the end: there is no fraction */
    const size_t n = strlen(calc.sDecimal), all = strlen(dst);
    if (all > n && !strcmp(dst + all - n, calc.sDecimal)) dst[all - n] = '\0';
}

void core_set_grouping(int on) { calc.usesep = !!on; update_lcd_display(); }

void core_set_locale(const char *decimal, const char *thousand)
{
    snprintf(calc.sDecimal,  sizeof(calc.sDecimal),  "%s", decimal);
    snprintf(calc.sThousand, sizeof(calc.sThousand), "%s", thousand);
    update_lcd_display();
}

void core_set_error_text(const char *text)
{
    snprintf(error_text, sizeof(error_text), "%s", text);
    if (calc.is_nan) display_rpn_result(&calc.code);        /* the language was switched while the display shows an error */
}

void core_set_layout(int layout)
{
    core_stat_open(0);
    flag_inv = flag_hyp = 0;
    calc.layout = layout;
    rpn_zero(&calc.code);
    if (calc.base != IDC_RADIO_DEC) mark_base();
    shown = expr_t();
    finished.clear();
    if (pending.empty()) entered = false;
    calc.sci_out = false;
    calc.base = IDC_RADIO_DEC;
    calc.size = IDC_RADIO_QWORD;
    calc.degr = IDC_RADIO_DEG;
    calc.ptr  = calc.buffer;
    calc.is_nan = false;
    display_rpn_result(&calc.code);
    if (calc_fixes) calc.buffer[0] = '\0';                  /* there is no number yet */
}

void core_reset(void)
{
    char dec[8], tho[8];

    flush_postfix();
    pending_clear();
    core_stat_clear();
    core_history_clear();
    memcpy(dec, calc.sDecimal, 8);
    memcpy(tho, calc.sThousand, 8);
    calc = calc_t();
    memcpy(calc.sDecimal,  dec[0] ? dec : ".", dec[0] ? 8 : 2);
    memcpy(calc.sThousand, tho[0] ? tho : ",", tho[0] ? 8 : 2);
    function_result = text_is_result = 0;
    rpn_zero(&formula_arg);
    start_rpn_engine();
    core_set_layout(CALC_LAYOUT_STANDARD);
}
