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
#include <cstdio>
#include <cstring>
#include <deque>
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
        "", "", "", "Or", "Xor", "And", "Lsh", "Rsh", "+", "-", "*", "/", "Mod", "^", "yroot"
    };
    return op < SIZEOF(signs) ? signs[op] : "";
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
        if (e.text.empty() || (e.prec == expr_t::ATOM && e.text.back() == ']')) return;
        e.text = in_parentheses(e, e.prec < expr_t::ATOM) + name;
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
    rpn_zero(&repeat_value);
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
    while (!pending.empty() && pending.back().operation != RPN_OPERATOR_PARENT
           && precedence(pending.back().operation) >= min_prec) {
        pending_t left = pending.back();
        pending.pop_back();
        rpn_copy(&repeat_value, &x->number);
        repeat_base = x->base;
        repeat_op = left.operation;
        repeat_source = x->source;
        if (!x->source.text.empty() && x->source.text.back() == '%') {      /* 55 - 19 % = = takes away 10.45 again, not 19% */
            repeat_source = expr_t();
            repeat_source.text = value_text(*x);
            repeat_source.number = true;
        }
        run_operator(x, &left, x, left.operation);
        if (calc.is_nan) { pending_clear(); return; }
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
    if (calc.is_nan) return;
    entry.expression = in_parentheses(x.source, false);
    entry.result = number_text(buffer);
    history.push_front(entry);
    if (history.size() > MAX_HISTORY) history.pop_back();
}

static void percent_text(expr_t *e)
{
    const bool minus = e->number && e->text[0] == '-';
    e->text = in_parentheses(*e, e->prec < expr_t::ATOM || minus) + "%";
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
        if (!calc.is_nan) pending_run(&x, precedence(op));
        repeat_op = 0;                                      /* 200 * 10 % = stays 20 */
    } else {
        /* 75 + 63 % shows 47.25, "=" adds it */
        rpn_copy(&left.number, op != RPN_OPERATOR_PARENT ? &pending.back().number : &left_value);
        run_operator(&x, &left, &x, RPN_OPERATOR_MULT);
        if (!calc.is_nan) run_operator(&x, &x, &hundred, RPN_OPERATOR_DIV);
        x.source = op != RPN_OPERATOR_PARENT ? percent : expr_t();      /* of the last result: only the number is shown */
    }
    rpn_copy(&calc.code, &x.number);
    shown = x.source;
    if (calc.is_nan) pending_clear();
    else             finished.clear();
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
    if (calc.is_nan) pending_clear();
    else             add_to_history(x);
    shown = expr_t();
    rpn_copy(&calc.code, &x.number);
    rpn_copy(&left_value, &x.number);
    if (finished.empty()) entered = false;                  /* only "=", or 0 and "=": there is no number */
}

static void pending_operator(unsigned int op)
{
    pending_t x = current_node();

    if (op_pressed && !pending.empty()) {                   /* 5 + * 3: the operator is replaced */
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
    const bool multiply = !op_pressed && entered && finished.empty() && calc.buffer[0];
    if (multiply) pending_operator(RPN_OPERATOR_MULT);
    if (calc.is_nan) return;
    if (multiply || op_pressed) rpn_zero(&calc.code);       /* 2 - ( - 3 ) is 2 - (0 - 3), not 2 - (2 - 3) */
    op_pressed = 0;
    finished.clear();
    p.operation = RPN_OPERATOR_PARENT;
    p.base = calc.base;
    pending.push_back(p);
    entered = false;
}

static void pending_close(void)
{
    pending_t x = current_node();
    if (!pending_parens()) return;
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

    sep   = calc.usesep && !calc.sci_in && !calc.sci_out && !calc.is_nan;
    group = (calc.base == IDC_RADIO_HEX || calc.base == IDC_RADIO_BIN) ? 4 : 3;
    dot   = strchr(tmp, '.');
    if (!dot) dot = tmp + strlen(tmp);

    for (p = tmp; *p; p++) {
        if (p == dot) {
            out += sprintf(out, "%s", calc.sDecimal);
            continue;
        }
        *out++ = *p;
        left = (int)(dot - p) - 1;      /* digits between this one and the point */
        if (sep && p < dot && left > 0 && left % group == 0 && *p != '-')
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
    const size_t n = strlen(calc.sDecimal), dot = calc.base == IDC_RADIO_DEC && n ? text.find(calc.sDecimal) : std::string::npos;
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

/* Hex, Oct, Bin: whether the number typed so far stays within the chosen size with this digit added */
static bool digit_fits(char digit)
{
    unsigned long long max = ~0ULL, base = 16, v = 0;
    const char *p;

    if (calc.size == IDC_RADIO_DWORD) max = 0xFFFFFFFFULL;
    if (calc.size == IDC_RADIO_WORD)  max = 0xFFFF;
    if (calc.size == IDC_RADIO_BYTE)  max = 0xFF;
    if (calc.base == IDC_RADIO_OCT)   base = 8;
    if (calc.base == IDC_RADIO_BIN)   base = 2;
    for (p = calc.buffer; p < calc.ptr; p++) v = v * base + digit_value(*p);
    return (unsigned)digit_value(digit) < base && v <= max / base;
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
    if (calc_fixes && calc.base != IDC_RADIO_DEC && idc != IDC_STATIC && idc != IDC_BUTTON_DOT
        && !digit_fits(key2code[i].key)) return;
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
            /* the engine would not keep more digits anyway */
            const char *p = calc.buffer;
            int digits = 0;
            while (p < calc.ptr && (*p == '-' || *p == '0' || *p == '.')) p++;
            for (; p < calc.ptr; p++) digits += *p != '.';
            if (digits >= DEC_INPUT_LIMIT && idc != IDC_BUTTON_DOT)
                return;
        }
        if (calc.sci_in) {
            if (idc != IDC_STATIC)
                calc.esp = (calc.esp * 10 + (key2code[i].key-'0')) % LOCAL_EXP_SIZE;
            if (calc.ptr == calc.buffer)
                snprintf(calc.ptr, end - calc.ptr, "0.e%+d", calc.esp);
            else {
                if (!strchr(calc.buffer, '.'))
                    *calc.ptr++ = '.';
                snprintf(calc.ptr, end - calc.ptr, "e%+d", calc.esp);
            }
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
    if (calc_fixes && calc.is_nan) {                        /* too large for Hex, Oct, Bin */
        rpn_zero(&calc.code);
        snprintf(buffer, size, "%s", error_text);
    }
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

/* Converts the memory to the current number base (the original does not do this) */
static void memory_to_current_base(void)
{
    if (!calc_fixes || calc.memory.base == calc.base) return;
    num_change_base(&calc.memory.number, calc.memory.base, calc.base);
    calc.memory.base = calc.base;
}

static void run_mem_op(calc_number_t *c, unsigned int op)
{
    calc_node_t cn;
    memory_to_current_base();
    cn.number = *c;
    cn.base = calc.base;
    run_operator(&calc.memory, &calc.memory, &cn, op);
    calc.is_memory = true;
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
    calc_number_t tmp;
    memory_to_current_base();
    rpn_copy(&tmp, &calc.memory.number);
    rpn_copy(&calc.memory.number, c);
    calc.memory.base = calc.base;
    if (calc.is_memory)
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
    calc.sci_in  = false;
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
    if (history[n].base != calc.base) num_change_base(&calc.code, history[n].base, calc.base);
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

/* ---------- pasting and unit conversion ---------- */

static calc_number_t formula_arg;       /* exact value for $ */

/* Runs one command of the string. Returns a pointer to the rest. */
static const char *sequence_step(const char *ptr)
{
    unsigned int x;
    int ch = (unsigned char)*ptr++;

    if (ch >= 'a' && ch <= 'z') ch += 'A' - 'a';
    if (ch == '\\')
        core_command(IDC_BUTTON_DAT);
    else if (ch == ':') {
        ch = *ptr;
        if (ch != '\0') ptr++;
        if (ch >= 'a' && ch <= 'z') ch += 'A' - 'a';
        switch (ch) {
        case 'C': core_command(IDC_BUTTON_MC); break;
        case 'E': core_command(IDC_BUTTON_EXP); break;
        case 'M': core_command(IDC_BUTTON_MS); break;
        case 'P': core_command(IDC_BUTTON_MP); break;
        case 'Q': core_command(IDC_BUTTON_CANC); break;
        case 'R': core_command(IDC_BUTTON_MR); break;
        }
    } else if (ch == '$') {
        strcpy(calc.buffer, calc.source);
        calc.ptr = calc.buffer + strlen(calc.buffer);
        if (calc_fixes) {
            rpn_copy(&calc.code, &formula_arg);
            shown = expr_t();
            function_result = 1;
            op_pressed = 0;
        }
    } else {
        for (x = 0; x < SIZEOF(key2code); x++) {
            if (!(key2code[x].mask & BITMASK_IS_ASCII) || (key2code[x].mask & BITMASK_IS_CTRL))
                continue;
            if (key2code[x].key == ch) {
                core_command(key2code[x].idc);
                break;
            }
        }
    }
    return ptr;
}

void core_paste(const char *text)
{
    if (!text || !*text) return;
    core_command(IDC_BUTTON_CE);
    while (*text) text = sequence_step(text);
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
    if (!calc.is_nan)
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
    unsigned int x;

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
    for (x = 0; x < SIZEOF(operator_codes); x++)
        if (idc == operator_codes[x]) break;

    convert_text2number(&calc.code);
    if (calc_fixes) {
        if (x == RPN_OPERATOR_PERCENT)    pending_percent();
        else if (x == RPN_OPERATOR_EQUAL) pending_equal();
        else                              pending_operator(x);
        cut_to_size();                                      /* FFFFF + Byte -: the first number stays as it is */
        display_rpn_result(&calc.code);
        op_pressed = !calc.is_nan && x != RPN_OPERATOR_PERCENT && x != RPN_OPERATOR_EQUAL;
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
    if (calc.sci_in) {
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

    function_result = 0;
    strcpy(old_text, calc.buffer);
    switch (idc) {
    /* these do not touch the number: the next operator still replaces the previous one */
    case IDC_CHECK_INV: case IDC_CHECK_HYP: case IDC_BUTTON_FE: case IDC_BUTTON_BACK:
    case IDC_RADIO_DEC: case IDC_RADIO_HEX: case IDC_RADIO_OCT: case IDC_RADIO_BIN:
    case IDC_RADIO_DEG: case IDC_RADIO_RAD: case IDC_RADIO_GRAD:
    case IDC_RADIO_QWORD: case IDC_RADIO_DWORD: case IDC_RADIO_WORD: case IDC_RADIO_BYTE:
    case IDC_BUTTON_MC: case IDC_BUTTON_MS: case IDC_BUTTON_MP:
    case IDC_BUTTON_STA:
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
    case IDC_CHECK_INV: flag_inv = !flag_inv; break;
    case IDC_CHECK_HYP: flag_hyp = !flag_hyp; break;

    case IDC_BUTTON_CE: {
        calc_number_t tmp;
        if (calc_fixes && calc.is_nan) { run_function(IDC_BUTTON_CANC); break; }    /* the same as C after an error */
        rpn_zero(&tmp);
        shown = expr_t();
        display_rpn_result(&tmp);
        if (calc_fixes) calc.buffer[0] = '\0';              /* as if Back had deleted it */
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
        }
        break;
    case IDC_RADIO_DEG: case IDC_RADIO_RAD: case IDC_RADIO_GRAD:
        calc.degr = idc;
        if (!calc_fixes) calc.is_nan = false;           /* here too */
        break;
    case IDC_RADIO_QWORD: case IDC_RADIO_DWORD: case IDC_RADIO_WORD: case IDC_RADIO_BYTE:
        calc.size = idc;
        calc.is_nan = false;
        convert_text2number(&calc.code);
        apply_int_mask(&calc.code);
        display_rpn_result(&calc.code);
        break;

    case IDC_BUTTON_0: case IDC_BUTTON_1: case IDC_BUTTON_2: case IDC_BUTTON_3:
    case IDC_BUTTON_4: case IDC_BUTTON_5: case IDC_BUTTON_6: case IDC_BUTTON_7:
    case IDC_BUTTON_8: case IDC_BUTTON_9: case IDC_BUTTON_DOT:
    case IDC_BUTTON_A: case IDC_BUTTON_B: case IDC_BUTTON_C:
    case IDC_BUTTON_D: case IDC_BUTTON_E: case IDC_BUTTON_F:
        if (calc.is_nan) break;
        shown = expr_t();
        /* 9 sqrt 5: a new number, not "35" as in the original */
        if (calc_fixes && after_function) {
            calc.ptr = calc.buffer;
            calc.buffer[0] = '\0';
        }
        build_operand(idc);
        break;

    case IDC_BUTTON_PERCENT: case IDC_BUTTON_ADD: case IDC_BUTTON_SUB:
    case IDC_BUTTON_MULT: case IDC_BUTTON_DIV: case IDC_BUTTON_MOD:
    case IDC_BUTTON_AND: case IDC_BUTTON_OR: case IDC_BUTTON_XOR:
    case IDC_BUTTON_LSH: case IDC_BUTTON_RSH: case IDC_BUTTON_EQU:
    case IDC_BUTTON_XeY: case IDC_BUTTON_XrY:
        run_binary(idc);
        break;

    case IDC_BUTTON_BACK: run_back(); break;
    case IDC_BUTTON_SIGN: run_sign(); break;
    case IDC_BUTTON_MC:
        rpn_zero(&calc.memory.number);
        calc.is_memory = false;
        break;
    case IDC_BUTTON_MR:
        if (calc_fixes && calc.is_nan) break;           /* only C or CE clears an error */
        if (calc.is_memory || calc_fixes) {             /* an empty memory is 0, as in XP */
            calc.is_nan = false;
            memory_to_current_base();
            rpn_copy(&calc.code, &calc.memory.number);
            cut_to_size();
            shown = expr_t();
            display_rpn_result(&calc.code);
        }
        break;
    case IDC_BUTTON_EXP:
        if (calc.sci_in || calc.is_nan || calc.buffer == calc.ptr) break;
        if (calc_fixes && strchr(calc.buffer, 'e')) break;     /* already has an exponent: 1.5e+20 */
        calc.sci_in = true;
        calc.esp = 0;
        build_operand(IDC_STATIC);
        break;
    case IDC_BUTTON_STA:
        stat_open = 1;
        break;
    default:
        if (is_bit(idc)) flip_bit(idc - IDC_BIT_FIRST);
        else             run_function(idc);
        break;
    }
    /* the number was edited: it is a new one, or the old one with another sign */
    if (idc == IDC_BUTTON_BACK || idc == IDC_BUTTON_EXP || idc == IDC_BUTTON_SIGN
        || idc == IDC_RADIO_QWORD || idc == IDC_RADIO_DWORD || idc == IDC_RADIO_WORD || idc == IDC_RADIO_BYTE)
        if (strcmp(old_text, calc.buffer)) {
            looks_different();
            if (idc == IDC_BUTTON_SIGN && !old_shown.text.empty()) shown.text = "negate(" + old_shown.text + ")";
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
            hit = (k->mask & BITMASK_IS_CTRL) ? (ctrl && ctrl - 'A' + 1 == k->key)
                                              : (!ctrl && ch && ch == k->key);
        else
            hit = key && key == k->key;
        if (hit && exists(k->idc, ctx)) return k->idc;
    }
    if (calc.layout == CALC_LAYOUT_SCIENTIFIC && key) {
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
    /* drop the trailing separator if there is no fractional part */
    if (!calc.is_nan && calc.base == IDC_RADIO_DEC && !strchr(calc.buffer, '.'))
        dst[strlen(dst) - strlen(calc.sDecimal)] = '\0';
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
    const int shown = calc.is_nan && !strcmp(calc.buffer, error_text);

    snprintf(error_text, sizeof(error_text), "%s", text);
    if (shown) {
        /* the language was switched while the display shows an error */
        const int at_start = calc.ptr == calc.buffer;
        snprintf(calc.buffer, sizeof(calc.buffer), "%s", text);
        calc.ptr = at_start ? calc.buffer : calc.buffer + strlen(calc.buffer);
        update_lcd_display();
    }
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
    calc.memory.base = calc_fixes ? IDC_RADIO_DEC : 0;
    function_result = text_is_result = 0;
    rpn_zero(&formula_arg);
    start_rpn_engine();
    core_set_layout(CALC_LAYOUT_STANDARD);
}
