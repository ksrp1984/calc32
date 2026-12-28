// The original ReactOS engine (double / int64). Used only by the tests: with it the button logic
// is compared with recordings of the original, and the new engine is compared with this one.
#pragma once
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" {
#include "calc.h"
}
enum { DEC_INPUT_LIMIT = 0 };                       // the original is limited only by the buffer

static inline bool num_is_finite(const calc_number_t *n) { return std::isfinite(n->f); }

static inline void num_change_base(calc_number_t *n, DWORD from, DWORD to)
{
    calc_number_t t = *n;
    if ((from == IDC_RADIO_DEC) == (to == IDC_RADIO_DEC)) return;
    if (to == IDC_RADIO_DEC) { n->f = logic_int2dbl(&t); return; }
    n->i = logic_dbl2int(&t);
    apply_int_mask(n);
}

static inline void num_from_int(calc_number_t *n, int v)
{
    if (calc.base == IDC_RADIO_DEC) n->f = v; else n->i = v;
}

static inline bool num_to_bits(const calc_number_t *n, unsigned long long *bits)
{
    calc_number_t t = *n;
    *bits = (unsigned long long)(calc.base == IDC_RADIO_DEC ? logic_dbl2int(&t) : t.i);
    return true;
}
static inline void num_from_bits(calc_number_t *n, unsigned long long bits, bool negative)
{
    if (calc.base != IDC_RADIO_DEC) n->i = (INT64)bits;
    else n->f = negative ? (double)(INT64)bits : (double)bits;
}
