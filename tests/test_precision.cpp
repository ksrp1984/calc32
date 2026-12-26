// All 32 digits against MPFR (512 bits), an independent library.
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <cmath>
#include <gmp.h>
#include <mpfr.h>

static std::string press(const std::string &keys)
{
    core_reset();
    core_set_layout(LAYOUT_SCIENTIFIC);
    for (const std::string &k : splitKeys(keys)) core_press(keyId(k));
    return core_display();
}

// The buttons that enter a number like -1.25e-300
static std::string typed(const std::string &v)
{
    const size_t e = v.find('e');
    auto part = [](std::string digits) {
        std::string s;
        const bool neg = digits[0] == '-';
        for (char c : digits.substr(neg)) (s += c) += ' ';
        return neg ? s + "neg " : s;
    };
    return part(v.substr(0, e)) + (e == std::string::npos ? "" : "exp " + part(v.substr(e + 1)));
}

struct Example { std::string f, x, y; };

static std::vector<Example> examples()
{
    const std::string wide = "0.001 0.1 0.5 0.7 1 1.5 2 3 7.25 10 99.9 1234.5678 98765432.1 1e25 1.7e40 1e300 1e9999 1e-5 1e-25 3e-300 1e-9999";
    const std::string mid  = "0.001 0.1 0.5 0.7 1 1.5 2 3 7.25 10 50.5 99.9 1e-20";
    const std::string unit = "0.001 0.1 0.25 0.5 0.7 0.9 0.999 1e-20";
    std::vector<Example> out;
    auto add = [&out](const char *f, const std::string &list) { for (const std::string &x : split(list, ' ')) out.push_back({ f, x, "" }); };
    add("ln", wide); add("log", wide); add("inv x^2", wide); add("inv x^3", wide);
    add("sin", mid + " 1234.5 1e10 1e25"); add("cos", mid); add("tan", mid);
    add("inv sin", unit); add("inv cos", unit); add("inv tan", wide);
    add("hyp sin", mid); add("hyp cos", mid); add("hyp tan", mid + " 150");
    add("inv hyp sin", mid); add("inv hyp tan", unit); add("inv hyp cos", "1.001 2 50 1e10");
    add("inv ln", mid + " 1000 20000 -3.5 -1000");
    add("inv log", mid + " -7.5 5000.5");
    add("n!", "5 30 100 0.5 3.7 25.25");
    for (const char *p : { "2 0.5", "2 100", "1.1 77.7", "1e300 0.3", "1e9000 0.5", "1e-9000 0.25", "9.9 -12.5", "0.5 200", "123456 1.5", "1.0001 123456" }) {
        const auto xy = split(p, ' ');
        out.push_back({ "x^y", xy[0], xy[1] });
    }
    return out;
}

static void compare(const std::string &f, const std::string &x, const std::string &y)
{
    const std::string got = press("rad " + typed(x) + f + ' ' + (y.empty() ? "" : typed(y) + "="));

    mpfr_t a, b, g, d;
    mpfr_inits(a, b, g, d, nullptr);
    const mpfr_rnd_t r = MPFR_RNDN;
    mpfr_set_str(a, x.c_str(), 10, r);
    if (!y.empty()) mpfr_set_str(b, y.c_str(), 10, r);
    if (f == "ln") mpfr_log(a, a, r);
    else if (f == "log") mpfr_log10(a, a, r);
    else if (f == "inv x^2") mpfr_sqrt(a, a, r);
    else if (f == "inv x^3") mpfr_cbrt(a, a, r);
    else if (f == "sin") mpfr_sin(a, a, r);
    else if (f == "cos") mpfr_cos(a, a, r);
    else if (f == "tan") mpfr_tan(a, a, r);
    else if (f == "inv sin") mpfr_asin(a, a, r);
    else if (f == "inv cos") mpfr_acos(a, a, r);
    else if (f == "inv tan") mpfr_atan(a, a, r);
    else if (f == "hyp sin") mpfr_sinh(a, a, r);
    else if (f == "hyp cos") mpfr_cosh(a, a, r);
    else if (f == "hyp tan") mpfr_tanh(a, a, r);
    else if (f == "inv hyp sin") mpfr_asinh(a, a, r);
    else if (f == "inv hyp cos") mpfr_acosh(a, a, r);
    else if (f == "inv hyp tan") mpfr_atanh(a, a, r);
    else if (f == "inv ln") mpfr_exp(a, a, r);
    else if (f == "inv log") mpfr_exp10(a, a, r);
    else if (f == "n!") { mpfr_add_ui(a, a, 1, r); mpfr_gamma(a, a, r); }
    else if (f == "x^y") mpfr_pow(a, a, b, r);
    else FAIL("no such function: " << f);

    std::string s = got;
    if (endsWith(s, ".")) s.pop_back();
    const bool parsed = mpfr_set_str(g, s.c_str(), 10, r) == 0;
    mpfr_sub(d, g, a, r);
    if (!mpfr_zero_p(a)) mpfr_div(d, d, a, r);
    const double error = std::fabs(mpfr_get_d(d, r));
    // plain notation of small numbers (0.000...) shows fewer significant digits
    const double shown = std::fabs(mpfr_get_d(a, r));
    double allowed = 1e-30;
    if (s.find('e') == std::string::npos && shown < 1 && shown > 0) allowed = std::fmax(allowed, 1e-31 / shown);
    char want[80];
    mpfr_snprintf(want, sizeof(want), "%.32Rg", a);
    mpfr_clears(a, b, g, d, nullptr);
    CAPTURE(got, want);
    CHECK(parsed);
    CHECK(error <= allowed);
}

TEST_CASE("digits against MPFR")
{
    prepare();
    mpfr_set_default_prec(512);
    for (const Example &e : examples())
        DYNAMIC_SECTION(e.f << ' ' << e.x << (e.y.empty() ? "" : " ") << e.y) { compare(e.f, e.x, e.y); }
}
