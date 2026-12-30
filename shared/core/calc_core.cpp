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
#include "operations.h"
#include "stack.h"
#include "tables.inc"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <iterator>
#include <string>

calc_t calc;
extern "C" { int calc_fixes = 1; }

static int  flag_inv, flag_hyp, stat_open;
static int  function_result;    /* the display shows a function result, not a typed number */
static int  text_is_result;     /* the same for the current command: calc.code already has the value */
static bool typing;             /* the number on the display is being typed: the next digit belongs to it */
static char lcd[MAX_CALC_SIZE * 4 + 16];
static char paren_text[16];
static char error_text[64] = "Error";

static void core_command(int idc);
static void prepare_rpn_result(calc_number_t *rpn, char *buffer, int size, int base);
static bool shows_zero(void);
static void cut_to_size(void);
static void end_typing(void);
static void convert_text2number(calc_number_t *a);
static void display_rpn_result(calc_number_t *rpn);
static std::string number_text(const char *number);
static std::string value_text(const calc_node_t &value);

static Operations operations(value_text);       /* operators, "=", "%" and parentheses */
static Stack      stack(value_text);            /* LAYOUT_RPN: what is there instead */
static expr_t     shown;                        /* where the number on the display comes from; empty: it is a plain number */

static bool rpn_mode(void) { return calc.layout == LAYOUT_RPN; }

/* ---------- the number on the display, with its text ---------- */

struct log_entry_t {
    std::string   expression, result;
    calc_number_t number;
    unsigned int  base, id;     /* id: expr_t::entry, 0 if there was "=" */
};
static std::deque<log_entry_t> history; /* the newest first */
enum { MAX_HISTORY = 100 };

/* The number was edited, or has another base or size */
static void looks_different(void)
{
    operations.number_changed();
    shown = expr_t();
}

/* A number in an expression. In reverse Polish notation there are only spaces between the numbers, so none within them */
static std::string operand_text(const char *number)
{
    const bool groups = calc.usesep;
    if (rpn_mode()) calc.usesep = false;
    const std::string text = number_text(number);
    calc.usesep = groups;
    return text;
}

static expr_t shown_expression(void)
{
    if (!shown.text.empty()) return shown;
    expr_t e;
    e.text = operand_text(calc.buffer);
    e.number = true;
    return e;
}

static std::string value_text(const calc_node_t &value)
{
    char buffer[MAX_CALC_SIZE];
    calc_number_t number = value.number;
    prepare_rpn_result(&number, buffer, sizeof(buffer), value.base);
    return operand_text(buffer);
}

/* The base has changed: the operands entered before are marked with the old one */
static void mark_base(void)
{
    operations.mark_base(calc.base == IDC_RADIO_HEX ? "[hex]" : calc.base == IDC_RADIO_OCT ? "[oct]" : calc.base == IDC_RADIO_BIN ? "[bin]" : "[dec]");
    looks_different();
}

static operand_t current_operand(void)
{
    operand_t x;
    rpn_copy(&x.number, &calc.code);
    x.base = calc.base;
    x.source = shown_expression();
    return x;
}

/* What an operation gave takes the place of the number. After an error nothing does */
static void take_result(const operand_t &x)
{
    if (calc.is_nan) return;
    calc.code = x.number;
    shown = x.source;
}

/* C, or everything typed was deleted: the display shows 0, and it is not being typed, as in "0.0" */
static bool nothing_typed(void)
{
    return operations.empty() && shown.text.empty() && (calc.ptr == calc.buffer || function_result) && shows_zero();
}

const char *core_expression(void)
{
    static std::string line;
    line = calc.is_nan || nothing_typed() ? operations.finished_line() : operations.line(shown_expression());
    return line.c_str();
}

static void add_to_history(const operand_t &x, unsigned int id = 0)
{
    if (x.source.number) return;                            /* "5 =" */
    char buffer[MAX_CALC_SIZE];
    log_entry_t entry;
    entry.number = x.number;
    entry.base = calc.base;
    entry.id = id;
    prepare_rpn_result(&entry.number, buffer, sizeof(buffer), calc.base);
    if (calc.is_nan) return;                                /* "1 / 0 =" */
    entry.expression = in_parentheses(x.source, false);
    entry.result = number_text(buffer);
    history.push_front(entry);
    if (history.size() > MAX_HISTORY) history.pop_back();
}

/* ---------- reverse Polish notation ---------- */

static operand_t x_before;                                  /* before this command; after an error these are the right ones */
static Stack     stack_before(value_text);
static bool      x_too_large;                               /* 99e+9999: it can still be corrected, but not be used */

/* At the beginning of every command, and of all that brings a number from elsewhere */
static void remember_stack(void)
{
    if (!rpn_mode() || calc.is_nan) return;
    text_is_result = function_result;
    x_before = current_operand();
    convert_text2number(&x_before.number);
    x_too_large = calc.is_nan;                              /* then the number is 0 */
    calc.is_nan = false;
    stack_before = stack;
}

/* The number on the display is about to go into the stack. False: it cannot, and the display shows the error */
static bool x_is_right(void)
{
    if (rpn_mode() && x_too_large) end_typing();
    return !calc.is_nan;
}

/* Another number is about to take the place of the one on the display, which goes up */
static bool number_comes(void)
{
    if (!rpn_mode()) return true;
    if (!x_is_right()) return false;
    stack.number_follows(x_before);
    return true;
}

static void take_x(const operand_t &x)
{
    take_result(x);
    if (shown.number) shown = expr_t();
    display_rpn_result(&calc.code);
}

/* The number on the display was calculated. The results that went into it leave the history: only the last one is of use */
static void log_result(unsigned int used, unsigned int used_too = 0)
{
    static unsigned int last_id;
    if (calc.is_nan) return;
    history.erase(std::remove_if(history.begin(), history.end(),
                                 [&](const log_entry_t &e) { return e.id && (e.id == used || e.id == used_too); }), history.end());
    shown.entry = ++last_id;
    add_to_history(current_operand(), shown.entry);
}

static void stack_operation(unsigned int op)                /* RPN_OPERATOR_*, EQUAL is Enter */
{
    operand_t x = current_operand();
    if (op == RPN_OPERATOR_EQUAL)        stack.enter(&x);
    else if (op == RPN_OPERATOR_PERCENT) stack.percent(&x);
    else                                 stack.operation(&x, op);
    take_x(x);
    if (op != RPN_OPERATOR_EQUAL) log_result(stack.used_x(), stack.used_y());
}

/* C clears everything, CE only the error */
static void clear_error(void)
{
    calc.is_nan = false;
    calc.base = x_before.base;                              /* 51! has no Hex number */
    calc.code = x_before.number;
    stack = stack_before;
    shown = x_before.source.number ? expr_t() : x_before.source;
    function_result = text_is_result = 0;
    display_rpn_result(&calc.code);
}

const char *core_stack(int level)
{
    static std::string text[CORE_STACK];
    char buffer[MAX_CALC_SIZE];
    const bool error = calc.is_nan;
    calc.is_nan = false;
    operand_t x = (error ? stack_before : stack)[level];
    prepare_rpn_result(&x.number, buffer, sizeof(buffer), calc.base);      /* it may say that there is no such Hex number */
    text[level] = number_text(buffer);
    calc.is_nan = error;
    return text[level].c_str();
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
    int n = calc_fixes ? operations.parentheses() : eval_parent_count();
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
    return calc.buffer != calc.ptr || (!operations.number_is_old() && shows_zero());
}

/* As in XP, a mode or memory key ends the typing: the next digit begins another number */
static void end_typing(void)
{
    typing = false;                                         /* also a 0 */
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
    if (calc.is_nan) snprintf(buffer, size, "%s", error_text);
    else             prepare_rpn_result_2(rpn, buffer, size, base);
}

static void set_rpn_result(calc_number_t *rpn)
{
    calc.sci_in = false;
    typing = false;
    prepare_rpn_result(rpn, calc.buffer, SIZEOF(calc.buffer), calc.base);
    if (calc.is_nan) rpn_zero(&calc.code);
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
    if (calc.is_nan) return;
    rpn_copy(&calc.memory.number, c);
    calc.memory.base = calc.base;
    if (calc.is_memory || calc_fixes)                       /* an empty memory is 0 */
        rpn_copy(c, &tmp);
    calc.is_memory = !rpn_is_zero(&calc.memory.number);
}

static void run_fe(calc_number_t *c) { (void)c; calc.sci_out = !calc.sci_out; }

static void run_canc(calc_number_t *c)
{
    operations.clear();
    stack.clear();
    shown = expr_t();
    flush_postfix();
    rpn_zero(c);
    calc.sci_out = false;
    flag_inv = flag_hyp = 0;
}

/* c is always &calc.code here */
static void run_rpar(calc_number_t *c)
{
    if (!calc_fixes) { exec_closeparent(c); return; }
    operand_t x = current_operand();
    operations.close(&x);
    take_result(x);
}

static void run_lpar(calc_number_t *c)
{
    if (!calc_fixes) { exec_infix2postfix(c, RPN_OPERATOR_PARENT); return; }
    operand_t x = current_operand();
    operations.open(&x, calc.buffer[0], shows_zero());
    take_result(x);
}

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
    operations.number_follows();
    shown = expr_t();
}

void core_stat_load(int n)
{
    statistic_t *p = stat_item(n);
    if (p == NULL) return;
    if (rpn_mode() && calc.is_nan) clear_error();
    remember_stack();
    if (!number_comes()) return;
    calc.is_nan = false;
    rpn_copy(&calc.code, &p->num);
    num_change_base(&calc.code, p->base, calc.base);
    cut_to_size();
    number_loaded();
    display_rpn_result(&calc.code);
}

/* ---------- history ---------- */

int         core_history_count(void)           { return (int)history.size(); }
const char *core_history_expression(int n)     { return history[n].expression.c_str(); }
const char *core_history_result(int n)         { return history[n].result.c_str(); }
int         core_history_base(int n)           { return (int)history[n].base; }
int         core_history_rpn(int n)            { return history[n].id != 0; }
void        core_history_clear(void)           { history.clear(); }

void core_constant(const char *symbol, const char *value)
{
    if (!core_enabled(IDC_BUTTON_PI) || calc.is_nan) return;
    remember_stack();
    if (!number_comes()) return;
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
    if (calc.is_nan) core_command(rpn_mode() ? IDC_BUTTON_CE : IDC_BUTTON_CANC);
    remember_stack();
    if (!number_comes()) return;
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
    text_is_result = 0;                                     /* it was, before the 0 */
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
    if (rpn_mode() && !calc.is_nan) {                       /* the number on the display goes up */
        remember_stack();
        end_typing();
    } else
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
    if (from == to || rpn_mode()) return;                   /* the formulas are not in that notation */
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
    if (!calc.is_nan) return;
    operations.stop(line);
    display_rpn_result(&calc.code);     /* it was too large before the formula */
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
    if (rpn_mode()) {
        if (calc.is_nan) display_rpn_result(&calc.code);
        else             stack_operation(x);
        return;
    }
    if (calc_fixes) {
        operand_t number = current_operand();
        if (x == RPN_OPERATOR_PERCENT)
            operations.percent(&number);
        else if (x == RPN_OPERATOR_EQUAL) {
            operations.equal(&number, nothing_typed());
            add_to_history(number);
            number.source = expr_t();                       /* the result is a plain number */
        } else
            operations.operation(&number, x, shows_zero());
        take_result(number);
        cut_to_size();                                      /* FFFFF + Byte -: the first number stays as it is */
        display_rpn_result(&calc.code);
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

/* The text of a function; its operand is the text of the number on the display. False: this one calculates nothing */
static bool function_text(int idc, int modifiers)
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
    case IDC_BUTTON_LEFTPAR: case IDC_BUTTON_RIGHTPAR:                      /* done by operations */
        return false;
    case IDC_BUTTON_MS:
        if (modifiers & MODIFIER_INV) number_loaded();                      /* exchanged with the memory */
        return false;
    case IDC_BUTTON_PI:
        shown = expr_t();
        shown.text = modifiers & MODIFIER_INV ? "2\xCF\x80" : "\xCF\x80";
        return false;
    }
    shown = expr_t();
    for (const auto &n : names)
        if (n.idc == idc) {
            shown.text = n.name[modifiers];
            const bool angle = (idc == IDC_BUTTON_SIN || idc == IDC_BUTTON_COS || idc == IDC_BUTTON_TAN) && !(modifiers & MODIFIER_HYP);
            if (angle && calc.degr == IDC_RADIO_RAD)  shown.text += " rad";
            if (angle && calc.degr == IDC_RADIO_GRAD) shown.text += " grad";
            if (rpn_mode()) {                                               /* 2 3 + sqrt, 5 1/x */
                const bool long_chain = e.text.size() > expr_t::MAX_LENGTH;
                if (strchr("/^", n.name[modifiers][strlen(n.name[modifiers]) - 1])) shown.text += "x";
                if (long_chain) { e = expr_t(); e.text = operand_text(calc.buffer); }
                shown.text = e.text + " " + shown.text;
                shown.below = e.below;
                shown.entry = e.entry;
                return true;
            }
            shown.text += "(" + e.text + ")";
            if (shown.text.size() > expr_t::MAX_LENGTH) shown = expr_t();
            return true;
        }
    return false;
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

    /* these do not use the number on the display, so it may be 99e+9999 */
    const bool another = idc == IDC_BUTTON_PI || idc == IDC_BUTTON_AVE || idc == IDC_BUTTON_SUM || idc == IDC_BUTTON_S;
    if (!another && idc != IDC_BUTTON_CANC) convert_text2number(&calc.code);
    const bool calculated = calc_fixes && function_text(idc, get_modifiers() & f->range);
    if (rpn_mode() && idc != IDC_BUTTON_CANC) {
        if (another) number_comes();
        if (idc == IDC_BUTTON_DAT) stack.number_deleted();              /* the next one takes its place, or the data would fill the stack */
        else                       stack.number_changed();
    }
    if (!calc.is_nan) cb(&calc.code);                                   /* 99e+9999 does not get into the memory or the statistics */
    cut_to_size();
    set_rpn_result(&calc.code);
    if (rpn_mode()) { if (calculated) log_result(shown.entry); }
    else if (calc.is_nan) operations.function_failed(shown);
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
    const bool had_error = calc.is_nan;
    if (rpn_mode()) {
        if (idc == IDC_BUTTON_LEFTPAR || idc == IDC_BUTTON_RIGHTPAR) return;
        const bool converts = idc == IDC_BUTTON_CE || (idc >= IDC_RADIO_HEX && idc <= IDC_RADIO_BIN) || idc == IDC_RADIO_QWORD
                           || idc == IDC_RADIO_DWORD || idc == IDC_RADIO_WORD || idc == IDC_RADIO_BYTE;
        if (had_error && converts) {
            clear_error();
            if (idc == IDC_BUTTON_CE) return;
        }
        remember_stack();
    }
    const int   after_function = text_is_result = function_result;
    const char *old_ptr = calc.ptr;
    char        old_text[MAX_CALC_SIZE];
    const expr_t old_shown = shown;
    const std::string old_line = core_expression();

    /* a key that does nothing leaves no trace: 5 + ) - 3 and 5 + Exp - 3 are 5 - 3; 0 has no sign */
    if (calc_fixes && idc == IDC_BUTTON_RIGHTPAR && !operations.parentheses()) { end_typing(); return; }
    if (calc_fixes && idc == IDC_BUTTON_EXP && !can_have_exponent()) return;
    if (calc_fixes && idc == IDC_BUTTON_SIGN && (calc.ptr == calc.buffer || text_is_result) && shows_zero()) {
        if (!typing) stack.number_changed();
        return;
    }
    function_result = 0;
    strcpy(old_text, calc.buffer);
    switch (idc) {
    /* these do not touch the number: the next operator still replaces the previous one */
    case IDC_CHECK_INV: case IDC_CHECK_HYP: case IDC_BUTTON_FE: case IDC_BUTTON_BACK:
    case IDC_RADIO_DEC: case IDC_RADIO_HEX: case IDC_RADIO_OCT: case IDC_RADIO_BIN:
    case IDC_RADIO_DEG: case IDC_RADIO_RAD: case IDC_RADIO_GRAD:
    case IDC_RADIO_QWORD: case IDC_RADIO_DWORD: case IDC_RADIO_WORD: case IDC_RADIO_BYTE:
    case IDC_BUTTON_MC: case IDC_BUTTON_MS: case IDC_BUTTON_MP:
    /* operations need to know */
    case IDC_BUTTON_LEFTPAR:
    case IDC_BUTTON_ADD: case IDC_BUTTON_SUB: case IDC_BUTTON_MULT: case IDC_BUTTON_DIV: case IDC_BUTTON_MOD:
    case IDC_BUTTON_AND: case IDC_BUTTON_OR:  case IDC_BUTTON_XOR:  case IDC_BUTTON_LSH: case IDC_BUTTON_RSH:
    case IDC_BUTTON_XeY: case IDC_BUTTON_XrY:
        break;
    default:
        operations.number_follows();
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
        operations.number_deleted();
        stack.number_deleted();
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
        if (!typing) number_comes();
        typing = true;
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

    case IDC_BUTTON_SWAP: case IDC_BUTTON_DROP: {
        if (!rpn_mode() || calc.is_nan || (idc == IDC_BUTTON_SWAP && !x_is_right())) break;
        operand_t x = x_before;
        if (idc == IDC_BUTTON_SWAP) stack.swap(&x);
        else                        stack.drop(&x);
        take_x(x);
        break;
    }
    case IDC_BUTTON_BACK:
        run_back();
        if (old_text[0] && !calc.buffer[0]) { typing = false; stack.number_deleted(); }
        break;
    case IDC_BUTTON_SIGN:
        run_sign();
        if (!strcmp(old_text, calc.buffer)) break;
        looks_different();
        stack.number_changed();
        if (old_shown.text.empty() || old_shown.text.size() > expr_t::MAX_LENGTH) break;
        if (rpn_mode()) {
            shown = old_shown;
            shown.text += " +/-";
            log_result(old_shown.entry);
        } else
            shown.text = "negate(" + old_shown.text + ")";
        break;
    case IDC_BUTTON_MC:
        rpn_zero(&calc.memory.number);
        calc.is_memory = false;
        end_typing();
        stack.number_changed();
        break;
    case IDC_BUTTON_MR:
        if (calc_fixes && calc.is_nan) break;           /* only C or CE clears an error */
        if (calc.is_memory || calc_fixes) {             /* an empty memory is 0, as in XP */
            calc.is_nan = false;
            if (!number_comes()) break;
            calc.code = memory_number();
            cut_to_size();
            shown = expr_t();
            display_rpn_result(&calc.code);
        }
        break;
    case IDC_BUTTON_EXP:
        if (!typing) number_comes();
        typing = true;
        if (calc_fixes && calc.buffer == calc.ptr) calc.ptr = strcpy(calc.buffer, "0") + 1;
        if (!calc_fixes && (calc.sci_in || calc.is_nan || calc.buffer == calc.ptr)) break;
        calc.sci_in = true;
        calc.esp = 0;
        build_operand(IDC_STATIC);
        looks_different();
        break;
    default:
        if (is_bit(idc)) { flip_bit(idc - IDC_BIT_FIRST); stack.number_changed(); }
        else             run_function(idc);
        break;
    }
    if (calc.is_nan && calc_fixes && !rpn_mode()) {     /* nothing goes on after an error: 5 + 0 ln, Hex, 3 = */
        operations.stop(old_line);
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
        if (k->idc == IDC_BUTTON_MOD && rpn_mode()) continue;       /* there is a button % */
        if (k->mask & BITMASK_IS_ASCII)
            hit = (k->mask & BITMASK_IS_CTRL ? ctrl - 'A' + 1 : ch) == k->key;
        else
            hit = key == k->key;
        if (hit && exists(k->idc, ctx)) return k->idc;
    }
    if (calc.layout == CALC_LAYOUT_SCIENTIFIC || rpn_mode()) {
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
    const bool keep = (layout == LAYOUT_RPN) != rpn_mode();
    if (keep && !calc.is_nan) {
        text_is_result = function_result;
        convert_text2number(&calc.code);
    }
    if (!keep || calc.is_nan) rpn_zero(&calc.code);
    calc.is_nan = false;
    core_stat_open(0);
    flag_inv = flag_hyp = 0;
    calc.layout = layout;
    if (keep) operations.clear();
    stack.clear();
    if (calc.base != IDC_RADIO_DEC) mark_base();
    shown = expr_t();
    operations.mode_changed();
    calc.sci_out = false;
    calc.base = IDC_RADIO_DEC;
    calc.size = IDC_RADIO_QWORD;
    calc.degr = IDC_RADIO_DEG;
    calc.ptr  = calc.buffer;
    calc.is_nan = false;
    display_rpn_result(&calc.code);
    if (keep) function_result = 0;
    if (keep && !shows_zero()) {
        operations.number_follows();
        stack.number_changed();
    } else if (calc_fixes) calc.buffer[0] = '\0';           /* there is no number yet */
}

void core_reset(void)
{
    char dec[8], tho[8];

    flush_postfix();
    operations.clear();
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
