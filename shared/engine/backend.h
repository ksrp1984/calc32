// The Ratpack engine. Types and functions mirror calc.h from ReactOS Calc,
// so that both engines share the button logic (core/).
#pragma once
#include <memory>
#include "calc_core.h"

struct RatHolder;                                   // owns a PRAT, see number.cpp

// An immutable rational number; a copy costs as much as copying a pointer.
// In Hex/Oct/Bin it is an integer from 0 to 2^64 - 1. An operation or a function may leave something else
// (a negative number, a fraction); apply_int_mask() then brings it back and cuts it to the chosen size.
struct calc_number_t {
    std::shared_ptr<const RatHolder> r;             // empty = 0
};

#define MAX_CALC_SIZE   256
#define LOCAL_EXP_SIZE  10000L
#define SIZEOF(_ar)     (sizeof(_ar)/sizeof((_ar)[0]))
enum { DEC_INPUT_LIMIT = 32 };                      // as in XP: 32 significant digits

enum {
    RPN_OPERATOR_PARENT, RPN_OPERATOR_PERCENT, RPN_OPERATOR_EQUAL,
    RPN_OPERATOR_OR, RPN_OPERATOR_XOR, RPN_OPERATOR_AND, RPN_OPERATOR_LSH, RPN_OPERATOR_RSH,
    RPN_OPERATOR_ADD, RPN_OPERATOR_SUB, RPN_OPERATOR_MULT, RPN_OPERATOR_DIV, RPN_OPERATOR_MOD,
    RPN_OPERATOR_POW, RPN_OPERATOR_SQR,
    RPN_OPERATOR_NONE
};

struct calc_node_t {
    calc_number_t number;
    unsigned int  operation = 0;
    unsigned int  base = 0;
};

struct statistic_t {
    calc_number_t num;
    unsigned int  base = 0;
    void         *next = nullptr;
};

enum { CALC_LAYOUT_SCIENTIFIC = 0, CALC_LAYOUT_STANDARD, CALC_LAYOUT_CONVERSION };

struct calc_t {
    unsigned int  layout = 0;
    char          buffer[MAX_CALC_SIZE] = {};
    char          source[MAX_CALC_SIZE] = {};
    char         *ptr = nullptr;
    calc_number_t code, prev;
    calc_node_t   memory;
    statistic_t  *stat = nullptr;
    bool          is_memory = false, is_nan = false, sci_out = false, sci_in = false, usesep = false;
    int           esp = 0;
    unsigned int  base = 0, size = 0, degr = 0;
    unsigned int  last_operator = 0, prev_operator = 0;
    char          sDecimal[8] = {}, sThousand[8] = {};
};
extern calc_t calc;

#define MODIFIER_INV    0x01
#define MODIFIER_HYP    0x02
#define NO_CHAIN        0x04

// rpn.cpp: operator stack
void run_operator(calc_node_t *result, calc_node_t *a, calc_node_t *b, unsigned int operation);
int  exec_infix2postfix(calc_number_t *, unsigned int);
void exec_closeparent(calc_number_t *);
int  eval_parent_count(void);
void flush_postfix(void);
void exec_change_infix(void);
void start_rpn_engine(void);

// number.cpp: functions of one variable
void rpn_sin(calc_number_t *c);   void rpn_cos(calc_number_t *c);   void rpn_tan(calc_number_t *c);
void rpn_asin(calc_number_t *c);  void rpn_acos(calc_number_t *c);  void rpn_atan(calc_number_t *c);
void rpn_sinh(calc_number_t *c);  void rpn_cosh(calc_number_t *c);  void rpn_tanh(calc_number_t *c);
void rpn_asinh(calc_number_t *c); void rpn_acosh(calc_number_t *c); void rpn_atanh(calc_number_t *c);
void rpn_int(calc_number_t *c);   void rpn_frac(calc_number_t *c);  void rpn_reci(calc_number_t *c);
void rpn_fact(calc_number_t *c);  void rpn_not(calc_number_t *c);   void rpn_sign(calc_number_t *c);
void rpn_pi(calc_number_t *c);    void rpn_2pi(calc_number_t *c);
void rpn_exp2(calc_number_t *c);  void rpn_exp3(calc_number_t *c);
void rpn_sqrt(calc_number_t *c);  void rpn_cbrt(calc_number_t *c);
void rpn_exp(calc_number_t *c);   void rpn_exp10(calc_number_t *c);
void rpn_ln(calc_number_t *c);    void rpn_log(calc_number_t *c);
void rpn_ave(calc_number_t *c);   void rpn_ave2(calc_number_t *c);
void rpn_sum(calc_number_t *c);   void rpn_sum2(calc_number_t *c);
void rpn_s(calc_number_t *c);     void rpn_s_m1(calc_number_t *c);
void rpn_dms2dec(calc_number_t *c); void rpn_dec2dms(calc_number_t *c);
void rpn_zero(calc_number_t *c);
void rpn_copy(calc_number_t *dst, calc_number_t *src);
int  rpn_is_zero(calc_number_t *c);
void apply_int_mask(calc_number_t *c);
bool num_to_bits(const calc_number_t *n, unsigned long long *bits);         // the whole part; false: it does not fit
void num_from_bits(calc_number_t *n, unsigned long long bits, bool negative);   // negative: bits are in two's complement

void prepare_rpn_result_2(calc_number_t *rpn, char *buffer, int size, int base);
void convert_text2number_2(calc_number_t *a);
void convert_real_integer(unsigned int base);

static inline bool num_is_finite(const calc_number_t *) { return true; }   // otherwise calc.is_nan is already set
void num_change_base(calc_number_t *n, unsigned int from, unsigned int to);

// operations for rpn.cpp; they set calc.is_nan on error
typedef void (*operator_call)(calc_number_t *r, const calc_number_t *a, const calc_number_t *b);
void op_add(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_sub(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_mul(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_div(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_mod(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_pow(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_root(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_and(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_or(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_xor(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_shl(calc_number_t *, const calc_number_t *, const calc_number_t *);
void op_shr(calc_number_t *, const calc_number_t *, const calc_number_t *);
long long num_to_i64(const calc_number_t *);
void      num_from_i64(calc_number_t *, long long);
void      num_from_int(calc_number_t *, int);
