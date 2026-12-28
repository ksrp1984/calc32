// Calculator numbers based on the Ratpack library (Microsoft, MIT).
// License of this file: GNU LGPL 2.1 or later.
#include "backend.h"
#include "Ratpack/ratpak.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

static const int      PRECISION = 32;               // significant digits, as in XP
static const uint32_t RADIX = 10;
static const int      MAX_EXP10 = 10000;            // from e+10000 on: "Error", as in XP

struct RatHolder {
    PRAT p;
    explicit RatHolder(PRAT x) : p(x) {}
    ~RatHolder() { destroyrat(p); }
    RatHolder(const RatHolder &) = delete;
    RatHolder &operator=(const RatHolder &) = delete;
};

namespace {

void init()
{
    static const bool once = (ChangeConstants(RADIX, PRECISION), true);
    (void)once;
}

// A mutable working copy; freed even when an exception is thrown
struct Rat {
    PRAT p = nullptr;
    Rat() { init(); DUPRAT(p, rat_zero); }
    explicit Rat(PRAT src) { init(); DUPRAT(p, src); }
    explicit Rat(const calc_number_t &n) { init(); DUPRAT(p, n.r ? n.r->p : rat_zero); }
    explicit Rat(int v) { init(); p = i32torat(v); }
    Rat(const Rat &o) { DUPRAT(p, o.p); }
    Rat &operator=(const Rat &o) { if (this != &o) { DUPRAT(p, o.p); } return *this; }
    ~Rat() { destroyrat(p); }

    void add(const Rat &b) { addrat(&p, b.p, PRECISION); }
    void sub(const Rat &b) { subrat(&p, b.p, PRECISION); }
    void mul(const Rat &b) { mulrat(&p, b.p, PRECISION); }
    void div(const Rat &b) { if (b.zero()) throw CALC_E_DIVIDEBYZERO; divrat(&p, b.p, PRECISION); }
    bool zero() const { return zerrat(p); }
    bool negative() const { return !zero() && SIGN(p) < 0; }
    void negate() { p->pp->sign = -p->pp->sign; }
    void settle();
    void trunc() { settle(); intrat(&p, RADIX, PRECISION); }
    bool integer() const { Rat t(*this); fracrat(&t.p, RADIX, PRECISION); return t.zero(); }
    // approximate decimal exponent, off by up to about ten
    double exp10() const
    {
        if (zero()) return 0;
        const double words = double(p->pp->cdigit) + p->pp->exp - p->pq->cdigit - p->pq->exp;
        return words * BASEXPWR * 0.30102999566398;
    }
};

Rat  power10(int n);
bool less(const Rat &a, const Rat &b) { return rat_lt(a.p, b.p, PRECISION); }

void store(calc_number_t *c, Rat &r)
{
    const double e = r.exp10();                     // a rough estimate; compare exactly near the limit
    if (e > MAX_EXP10 - 50) {
        static const Rat limit = [] { Rat t = power10(MAX_EXP10 / 2); t.mul(Rat(t)); return t; }();
        Rat a(r);
        if (a.negative()) a.negate();
        if (e > MAX_EXP10 + 50 || !less(a, limit)) { calc.is_nan = true; return; }
    }
    if (r.zero() || e < -MAX_EXP10) { c->r.reset(); return; }
    r.settle();
    c->r = std::make_shared<const RatHolder>(r.p);
    r.p = nullptr;
}

// All calculations go through this function: Ratpack reports errors as exceptions
template <class F> void calculate(calc_number_t *out, F f)
{
    try {
        Rat r = f();
        store(out, r);
    } catch (...) {
        calc.is_nan = true;
    }
}
template <class F> void unary(calc_number_t *c, F f)
{
    calculate(c, [&] { Rat r(*c); f(r); return r; });
}

Rat power(const Rat &a, const Rat &b)
{
    Rat r(a);
    // powrat takes (-2)^(6/2) for the square root of (-2)^6, which is 8
    if (a.negative()) powratcomp(&r.p, b.p, RADIX, PRECISION);
    else              powrat(&r.p, b.p, RADIX, PRECISION);
    return r;
}

Rat power10(int n) { return power(Rat(10), Rat(n)); }

// x = m * 10^k, where m has an "ordinary" size: for huge numbers
// the Ratpack logarithm loses precision (ln 1e9999 gives 0)
int split10(Rat &x)
{
    const double e = x.exp10();
    if (std::fabs(e) < 25) return 0;
    const int k = int(e);
    x.div(power10(k));
    return k;
}

Rat ln(Rat x)
{
    if (x.zero() || x.negative()) throw CALC_E_DOMAIN;
    const int k = split10(x);
    lograt(&x.p, PRECISION);
    if (k) { Rat t(ln_ten); t.mul(Rat(k)); x.add(t); }
    return x;
}

// a^b, b may be fractional
Rat powerAny(const Rat &a, const Rat &b)
{
    Rat m(a);
    if (a.zero() || b.integer()) return power(a, b);
    const int k = split10(m);
    Rat r = power(m, b);
    if (k) { Rat e(b); e.mul(Rat(k)); r.mul(power(Rat(10), e)); }
    return r;
}

Rat fromU64(unsigned long long v)
{
    Rat hi(0), lo(0), two32(1);
    destroyrat(hi.p); hi.p = Ui32torat(uint32_t(v >> 32));
    destroyrat(lo.p); lo.p = Ui32torat(uint32_t(v));
    destroyrat(two32.p); two32.p = Ui32torat(65536);
    two32.mul(two32);
    hi.mul(two32);
    hi.add(lo);
    return hi;
}

Rat whole(Rat r)
{
    r.trunc();
    if (r.exp10() > 60) throw CALC_E_OVERFLOW;      // the lowest digits are unknown by then
    return r;
}

// Integer part modulo 2^64 (two's complement)
unsigned long long toU64(const Rat &n)
{
    Rat r = whole(n);
    if (r.zero()) return 0;
    const bool neg = r.negative();
    if (neg) r.negate();
    Rat mod = fromU64(1ULL << 63);
    mod.mul(Rat(2));
    if (!less(r, mod)) remrat(&r.p, mod.p);
    const std::wstring s = RatToString(r.p, NumberFormat::Float, RADIX, PRECISION);
    unsigned long long v = 0;
    for (wchar_t ch : s) if (ch >= L'0' && ch <= L'9') v = v * 10 + unsigned(ch - L'0');
    return neg ? 0 - v : v;
}

AngleType angle()
{
    switch (calc.degr) {
    case IDC_RADIO_RAD:  return AngleType::Radians;
    case IDC_RADIO_GRAD: return AngleType::Gradians;
    default:             return AngleType::Degrees;
    }
}
bool decimal() { return calc.base == IDC_RADIO_DEC; }

} // namespace

// ---------- conversions ----------

long long num_to_i64(const calc_number_t *n)
{
    try { return (long long)toU64(Rat(*n)); }
    catch (...) { calc.is_nan = true; return 0; }
}

void num_from_i64(calc_number_t *n, long long v)
{
    calculate(n, [&] {
        Rat r = fromU64(v < 0 ? 0 - (unsigned long long)v : (unsigned long long)v);
        if (v < 0) r.negate();
        return r;
    });
}

static void num_from_u64(calc_number_t *n, unsigned long long v) { calculate(n, [&] { return fromU64(v); }); }

void num_from_int(calc_number_t *n, int v) { calculate(n, [&] { return Rat(v); }); }

void apply_int_mask(calc_number_t *n)
{
    unsigned long long mask = ~0ULL;
    switch (calc.size) {
    case IDC_RADIO_DWORD: mask = 0xFFFFFFFFULL; break;
    case IDC_RADIO_WORD:  mask = 0xFFFF; break;
    case IDC_RADIO_BYTE:  mask = 0xFF; break;
    }
    num_from_u64(n, (unsigned long long)num_to_i64(n) & mask);
}

// From -2^63, in two's complement, to 2^64 - 1
bool num_to_bits(const calc_number_t *n, unsigned long long *bits)
{
    static const Rat low = [] { Rat r = power(Rat(2), Rat(63)); r.negate(); return r; }(), high = power(Rat(2), Rat(64));
    try {
        Rat r(*n);
        r.trunc();
        if (less(r, low) || !less(r, high)) return false;
        *bits = toU64(r);
        return true;
    } catch (...) { return false; }
}
void num_from_bits(calc_number_t *n, unsigned long long bits, bool negative)
{
    if (negative) num_from_i64(n, (long long)bits); else num_from_u64(n, bits);
}

void num_change_base(calc_number_t *n, unsigned int from, unsigned int to)
{
    if (from == IDC_RADIO_DEC && to != IDC_RADIO_DEC) apply_int_mask(n);
    // Hex, Oct and Bin have no sign, so the way back is always unsigned, as in XP
    if (from != IDC_RADIO_DEC && to == IDC_RADIO_DEC)
        calculate(n, [&] { return fromU64(toU64(Rat(*n))); });
}

void convert_real_integer(unsigned int base) { num_change_base(&calc.code, calc.base, base); }

// A number as it is typed or shown: "-1.25", "1.e+40"
static Rat parse(std::string s)
{
    std::string e;
    const bool neg = !s.empty() && s[0] == '-';
    if (neg) s.erase(0, 1);
    bool eneg = false;
    const size_t i = s.find('e');
    if (i != std::string::npos) {
        e = s.substr(i + 1);
        s.erase(i);
        if (!e.empty() && (e[0] == '+' || e[0] == '-')) { eneg = e[0] == '-'; e.erase(0, 1); }
    }
    Rat r;
    e.erase(0, e.find_first_not_of('0'));
    if (e.find_first_not_of("0123456789") != std::string::npos) throw CALC_E_DOMAIN;
    if (e.size() > 5) {
        if (eneg) return r;                 // 0
        throw CALC_E_OVERFLOW;
    }
    destroyrat(r.p);
    r.p = StringToRat(neg, std::wstring(s.begin(), s.end()), eneg, std::wstring(e.begin(), e.end()), RADIX, PRECISION);
    if (r.p == nullptr) throw CALC_E_DOMAIN;
    return r;
}

void convert_text2number_2(calc_number_t *a)
{
    unsigned long long u = 0;
    switch (calc.base) {
    case IDC_RADIO_HEX: u = std::strtoull(calc.buffer, nullptr, 16); break;
    case IDC_RADIO_OCT: u = std::strtoull(calc.buffer, nullptr, 8); break;
    case IDC_RADIO_BIN:
        for (const char *p = calc.buffer; *p; p++) u = (u << 1) | (*p == '1');
        break;
    default:
        calculate(a, [] { return parse(calc.buffer); });
        return;
    }
    num_from_u64(a, u);
}

// Numbers below 0.1. Ratpack counts the zeros after the point as digits and so drops the last ones;
// XP shows 32 significant digits and turns to 1.23e-4 only when the number needs more than 35 places, or with F-E.
static std::string small_number(const Rat &r, const std::string &usual, bool scientific)
{
    Rat m(r);
    if (m.negative()) m.negate();
    Rat tenth(1); tenth.div(Rat(10));
    if (!less(m, tenth)) return usual;

    const std::wstring sci = RatToString(m.p, NumberFormat::Scientific, RADIX, PRECISION);
    const size_t e = sci.find(L"e-");
    if (e == std::wstring::npos) return usual;
    int k = std::stoi(sci.substr(e + 2));
    m.mul(power10(k));                              // now from 1 to 10: all 32 digits are shown
    if (less(m, Rat(1))) { m.mul(Rat(10)); k++; }
    const std::wstring t = RatToString(m.p, NumberFormat::Float, RADIX, PRECISION);
    if (t.size() > 1 && t[1] == L'0') k--;          // 9.99... was rounded up to 10
    std::string digits;
    for (wchar_t ch : t) if (ch >= L'0' && ch <= L'9') digits += char(ch);
    digits.erase(digits.find_last_not_of('0') + 1);

    std::string s = r.negative() ? "-" : "";
    if (!scientific && int(digits.size()) + k <= PRECISION + 3) return s + "0." + std::string(size_t(k - 1), '0') + digits;
    return s + digits.substr(0, 1) + "." + digits.substr(1) + "e-" + std::to_string(k);
}

static std::string shown(Rat r, bool scientific)
{
    const std::wstring w = RatToString(r.p, scientific ? NumberFormat::Scientific : NumberFormat::Float, RADIX, PRECISION);
    const std::string s(w.begin(), w.end());
    return r.zero() ? s : small_number(r, s, scientific);
}

// log 1000 is 2.9999999999999999999999999999999999999. The display shows 3, but Int would make 2 of it. So a number with such a
// rounding error becomes the one shown: if that is whole or short (8 digits less than there is room for), and if it is nearly
// the same. The errors are below 1e-36; a larger difference is a real fraction that has no room on the display.
// Exact numbers stay as they are: only fractions that Ratpack has cut, see trimit(), have a denominator of 5 words
void Rat::settle()
{
    if (zero() || g_ratio * (p->pq->cdigit + p->pq->exp - 1) <= PRECISION) return;
    const std::string s = shown(*this, false);
    const bool whole = s.find('.') >= s.size() - 1;             // or there is no point
    if (!whole && s.size() - s.find_first_of("123456789") > size_t(PRECISION - 8)) return;

    static const Rat limit = power10(-35);
    const Rat round = parse(s);
    Rat error(round);
    error.div(*this);
    _subrat(&error.p, rat_one, PRECISION);
    if (error.negative()) error.negate();
    if (less(error, limit)) *this = round;
}

void prepare_rpn_result_2(calc_number_t *n, char *buffer, int size, int base)
{
    if (base == IDC_RADIO_DEC) {
        snprintf(buffer, size, "%s", shown(Rat(*n), calc.sci_out).c_str());
        return;
    }
    const unsigned long long u = (unsigned long long)num_to_i64(n);
    const unsigned bits = base == IDC_RADIO_HEX ? 4 : base == IDC_RADIO_OCT ? 3 : 1;     // in one digit
    std::string s;
    for (unsigned long long v = u; v; v >>= bits) s.insert(s.begin(), "0123456789ABCDEF"[v & ((1u << bits) - 1)]);
    snprintf(buffer, size, "%s", u ? s.c_str() : "0");
}

// ---------- operations ----------

#define BINARY(name, body) \
    void name(calc_number_t *r, const calc_number_t *x, const calc_number_t *y) \
    { calculate(r, [&] { Rat a(*x), b(*y); body; return a; }); }

BINARY(op_add, a.add(b))
BINARY(op_sub, a.sub(b))
BINARY(op_mul, a.mul(b))
BINARY(op_div, a.div(b))
BINARY(op_mod, if (b.zero()) throw CALC_E_INDEFINITE; remrat(&a.p, b.p))
BINARY(op_pow, a = powerAny(a, b))
BINARY(op_root, { Rat inv(1); inv.div(b); const bool odd = a.negative() && b.integer() && (toU64(b) & 1);
                  if (odd) a.negate();
                  a = powerAny(a, inv);
                  if (odd) a.negate(); })

static void shift(calc_number_t *r, const calc_number_t *x, const calc_number_t *y, int dir)
{
    calculate(r, [&] {
        Rat a(*x), n(*y);
        n.trunc();
        if (n.exp10() > 9 || less(Rat(40000), n) || less(n, Rat(-40000))) throw CALC_E_OVERFLOW;
        if (dir < 0) n.negate();
        a.mul(power(Rat(2), n));
        return a;
    });
}
void op_shl(calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { shift(r, a, b, 1); }
void op_shr(calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { shift(r, a, b, -1); }

// And, Or, Xor of whole numbers of any size: in Dec 2^64 - 1 Or 0 is 2^64 - 1, not -1. A negative number is in two's
// complement of 256 bits, which is more than whole() lets through
static void logic(calc_number_t *r, const calc_number_t *x, const calc_number_t *y, void (*f)(PRAT *, PRAT, uint32_t, int32_t))
{
    calculate(r, [&] {
        static const Rat size = power(Rat(2), Rat(256)), half = power(Rat(2), Rat(255));
        Rat a = whole(Rat(*x)), b = whole(Rat(*y));
        if (a.negative()) a.add(size);
        if (b.negative()) b.add(size);
        f(&a.p, b.p, RADIX, PRECISION);
        if (!less(a, half)) _subrat(&a.p, size.p, PRECISION);       // subrat takes 2^256 - 1 for 2^256
        return a;
    });
}
void op_and(calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { logic(r, a, b, andrat); }
void op_or (calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { logic(r, a, b, orrat); }
void op_xor(calc_number_t *r, const calc_number_t *a, const calc_number_t *b) { logic(r, a, b, xorrat); }

// ---------- functions ----------

// sin(1e9999) would need ten thousand digits of pi, which takes minutes
static void check_angle(const Rat &r) { if (r.exp10() > 100) throw CALC_E_DOMAIN; }

void rpn_sin(calc_number_t *c)  { unary(c, [](Rat &r) { check_angle(r); sinanglerat(&r.p, angle(), RADIX, PRECISION); }); }
void rpn_cos(calc_number_t *c)  { unary(c, [](Rat &r) { check_angle(r); cosanglerat(&r.p, angle(), RADIX, PRECISION); }); }
void rpn_tan(calc_number_t *c)  { unary(c, [](Rat &r) { check_angle(r); tananglerat(&r.p, angle(), RADIX, PRECISION); }); }
void rpn_asin(calc_number_t *c) { unary(c, [](Rat &r) { asinanglerat(&r.p, angle(), RADIX, PRECISION); }); }
void rpn_acos(calc_number_t *c) { unary(c, [](Rat &r) { acosanglerat(&r.p, angle(), RADIX, PRECISION); }); }
void rpn_atan(calc_number_t *c)
{
    unary(c, [](Rat &r) {
        // Ratpack gets the sign wrong for huge numbers; use arctan x = 90 - arctan(1/x)
        const bool neg = r.negative(), big = r.exp10() > 25;
        if (neg) r.negate();
        if (big) { Rat inv(1); inv.div(r); r = inv; }
        atananglerat(&r.p, angle(), RADIX, PRECISION);
        if (big) {
            Rat right(angle() == AngleType::Degrees ? 90 : 100);
            if (angle() == AngleType::Radians) right = Rat(pi_over_two);
            right.sub(r);
            r = right;
        }
        if (neg) r.negate();
    });
}

void rpn_sinh(calc_number_t *c)  { unary(c, [](Rat &r) { sinhrat(&r.p, RADIX, PRECISION); }); }
void rpn_cosh(calc_number_t *c)  { unary(c, [](Rat &r) { coshrat(&r.p, RADIX, PRECISION); }); }
void rpn_tanh(calc_number_t *c)
{
    unary(c, [](Rat &r) {
        // beyond this 32 digits cannot tell it from one, and sinh and cosh overflow
        if (less(Rat(100), r)) r = Rat(1);
        else if (less(r, Rat(-100))) r = Rat(-1);
        else tanhrat(&r.p, RADIX, PRECISION);
    });
}
void rpn_asinh(calc_number_t *c) { unary(c, [](Rat &r) { asinhrat(&r.p, RADIX, PRECISION); }); }
void rpn_acosh(calc_number_t *c) { unary(c, [](Rat &r) { acoshrat(&r.p, RADIX, PRECISION); }); }
void rpn_atanh(calc_number_t *c) { unary(c, [](Rat &r) { atanhrat(&r.p, PRECISION); }); }

void rpn_int(calc_number_t *c)  { unary(c, [](Rat &r) { r.trunc(); }); }
void rpn_frac(calc_number_t *c) { unary(c, [](Rat &r) { fracrat(&r.p, RADIX, PRECISION); }); }
void rpn_reci(calc_number_t *c) { unary(c, [](Rat &r) { Rat one(1); one.div(r); r = one; }); }
void rpn_sign(calc_number_t *c) { unary(c, [](Rat &r) { r.negate(); }); }
void rpn_pi(calc_number_t *c)   { unary(c, [](Rat &r) { r = Rat(pi); }); }
void rpn_2pi(calc_number_t *c)  { unary(c, [](Rat &r) { r = Rat(two_pi); }); }

void rpn_not(calc_number_t *c)  { unary(c, [](Rat &r) { r = whole(r); r.add(Rat(1)); r.negate(); }); }

void rpn_fact(calc_number_t *c)
{
    unary(c, [](Rat &r) {
        // fractional values use the gamma function, as in XP
        if (less(Rat(3248), r) || less(r, Rat(-1000))) throw CALC_E_OVERFLOW;
        factrat(&r.p, RADIX, PRECISION);
        if (!decimal() && r.exp10() > 40) throw CALC_E_OVERFLOW;
    });
    if (!decimal() && !calc.is_nan) apply_int_mask(c);
}

static void int_or_real(calc_number_t *c, int power_of)
{
    if (!decimal()) {
        unsigned long long v = (unsigned long long)num_to_i64(c), r = 1;
        while (power_of--) r *= v;
        num_from_i64(c, (long long)r);
        return;
    }
    unary(c, [&](Rat &r) { Rat a(r); for (int i = 1; i < power_of; i++) r.mul(a); });
}
void rpn_exp2(calc_number_t *c) { int_or_real(c, 2); }
void rpn_exp3(calc_number_t *c) { int_or_real(c, 3); }

// Integer n-th root, rounded down
static unsigned long long int_root(unsigned long long v, unsigned n)
{
    if (n == 1 || v < 2) return v;
    unsigned long long lo = 1, hi = n == 2 ? 0xFFFFFFFFULL : 0x3FFFFFULL;   // 2^(64/n)
    while (lo < hi) {
        const unsigned long long mid = lo + (hi - lo + 1) / 2;
        unsigned long long p = 1;
        unsigned i = 0;
        while (i < n && p <= v / mid) { p *= mid; i++; }                    // p never exceeds v
        if (i == n) lo = mid; else hi = mid - 1;
    }
    return lo;
}

void rpn_sqrt(calc_number_t *c)
{
    if (!decimal()) { num_from_i64(c, (long long)int_root((unsigned long long)num_to_i64(c), 2)); return; }
    unary(c, [](Rat &r) { if (r.negative()) throw CALC_E_DOMAIN; r = powerAny(r, Rat(rat_half)); });
}
void rpn_cbrt(calc_number_t *c)
{
    if (!decimal()) { num_from_i64(c, (long long)int_root((unsigned long long)num_to_i64(c), 3)); return; }
    calc_number_t three;
    num_from_int(&three, 3);
    op_root(c, c, &three);
}

void rpn_exp(calc_number_t *c)   { unary(c, [](Rat &r) { exprat(&r.p, RADIX, PRECISION); }); }
void rpn_exp10(calc_number_t *c) { unary(c, [](Rat &r) { r = power(Rat(10), r); }); }
void rpn_ln(calc_number_t *c)    { unary(c, [](Rat &r) { r = ln(r); }); }
void rpn_log(calc_number_t *c)
{
    unary(c, [](Rat &r) {
        if (r.zero() || r.negative()) throw CALC_E_DOMAIN;
        const int k = split10(r);
        log10rat(&r.p, PRECISION);
        r.add(Rat(k));
    });
}

// Degrees.minutes_seconds: 1.5 -> 1.3 (1 degree 30 minutes). Fractions of a second are kept, as in XP.
void rpn_dec2dms(calc_number_t *c)
{
    unary(c, [](Rat &r) {
        Rat d(r), m(r), s;
        d.trunc();
        m.sub(d); m.mul(Rat(60));
        s = m; m.trunc();
        s.sub(m); s.mul(Rat(60));
        m.div(Rat(100)); s.div(Rat(10000));
        r = d; r.add(m); r.add(s);
    });
}
void rpn_dms2dec(calc_number_t *c)
{
    unary(c, [](Rat &r) {
        Rat d(r), m(r), s;
        d.trunc();
        m.sub(d); m.mul(Rat(100));
        s = m; m.trunc();
        s.sub(m); s.mul(Rat(100));
        m.div(Rat(60)); s.div(Rat(3600));
        r = d; r.add(m); r.add(s);
    });
}

// ---------- statistics ----------

static Rat stat_sum(bool squares)
{
    Rat sum(0);
    for (const statistic_t *p = calc.stat; p; p = static_cast<const statistic_t *>(p->next)) {
        Rat v(p->num);
        if (squares) v.mul(Rat(v));
        sum.add(v);
    }
    return sum;
}
static void stat_result(calc_number_t *c, bool squares, bool average)
{
    calculate(c, [&] {
        Rat r = stat_sum(squares);
        const int n = calc_stat_count();
        if (average && n) r.div(Rat(n));
        return r;
    });
    if (!decimal()) apply_int_mask(c);
}
void rpn_ave(calc_number_t *c)  { stat_result(c, false, true); }
void rpn_ave2(calc_number_t *c) { stat_result(c, true, true); }
void rpn_sum(calc_number_t *c)  { stat_result(c, false, false); }
void rpn_sum2(calc_number_t *c) { stat_result(c, true, false); }

static void deviation(calc_number_t *c, int minus)
{
    calculate(c, [&] {
        const int n = calc_stat_count();
        Rat dev(0);
        if (n == 0) return dev;
        Rat ave = stat_sum(false);
        ave.div(Rat(n));
        for (const statistic_t *p = calc.stat; p; p = static_cast<const statistic_t *>(p->next)) {
            Rat v(p->num);
            v.sub(ave);
            v.mul(Rat(v));
            dev.add(v);
        }
        dev.div(Rat(n - minus));
        return powerAny(dev, Rat(rat_half));
    });
    if (!decimal()) apply_int_mask(c);
}
void rpn_s(calc_number_t *c)    { deviation(c, 0); }
void rpn_s_m1(calc_number_t *c) { deviation(c, 1); }

// ---------- other ----------

void rpn_zero(calc_number_t *c) { c->r.reset(); }
void rpn_copy(calc_number_t *dst, calc_number_t *src) { *dst = *src; }
int  rpn_is_zero(calc_number_t *c) { return !c->r; }
