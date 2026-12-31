// The button logic against a model that shares no code with it.
//
// Random calculations are built as expressions, so their value is known without knowing how the calculator works:
// it comes from plain double or uint64_t arithmetic. The display is checked after every key, and several
// calculations follow each other without a reset, so that something left over from one shows up in the next.
//
// test_engines and test_golden compare two engines that share the button logic and cannot see a mistake in it.
// "(2 + 3) =" gave 8 in two releases because of that.
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <algorithm>
#include <cfloat>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>

namespace {

struct Unsure {};               // the model cannot tell the answer: rounding decides it

// A number with a bound for its rounding error; the bound is 0 while the value is exact
struct Decimal {
    double v = 0, error = 0;
    bool   failed = false;      // the calculator must show "Error"

    static Decimal make(double v, double error, bool exact = false)
    {
        if (!std::isfinite(v) || std::fabs(v) > 1e100 || (v != 0 && std::fabs(v) < 1e-100)) throw Unsure();
        if (!exact || std::fabs(v) > 9e15) error += std::fabs(v) * 4 * DBL_EPSILON;
        if (error > 1e-6 * std::max(1.0, std::fabs(v))) throw Unsure();
        return { v, error, false };
    }
    static Decimal failure() { return { 0, 0, true }; }
    bool nearZero() const
    {
        if (v == 0 && error == 0) return true;
        if (std::fabs(v) <= 1000 * error) throw Unsure();
        return false;
    }
    bool shownAs(const std::string &text) const
    {
        double shown;
        if (failed) return text == "Error";
        return toDouble(text, &shown) && std::fabs(shown - v) <= 4 * error + 4 * DBL_EPSILON * std::fabs(v);
    }
    std::string text() const { std::ostringstream o; o.precision(17); o << v; return failed ? "Error" : o.str(); }
};

struct DecimalMode {
    using Value = Decimal;
    std::vector<std::vector<std::string>> operators;        // from the lowest precedence
    std::vector<std::string> functions;
    std::string setup;
    bool percent, parentheses;

    explicit DecimalMode(bool scientific)
        : operators { { "+", "-" }, { "*", "/" } },
          functions { "sqrt", "1/x", "neg" }, percent(!scientific), parentheses(scientific)
    {
        if (!scientific) return;
        operators.push_back({ "x^y" });
        functions = { "x^2", "x^3", "neg", "ln", "log", "sin", "cos", "int", "inv x^2", "inv x^3" };
    }
    Value zero() const { return {}; }
    bool fits(const Value &, int) const { return true; }
    bool whole(const Value &a) const { return a.v == std::floor(a.v); }
    // The number as the bit panel shows it, if the model knows it exactly
    bool bits(const Value &a, uint64_t *b) const
    {
        *b = uint64_t(int64_t(a.v));
        return !a.failed && a.error == 0 && std::fabs(a.v) < 9e15;
    }
    Value read(const std::string &s) const
    {
        double v;
        if (!toDouble(s, &v)) throw std::logic_error("not a number: " + s);
        return Value::make(v, 0, s.size() < 16 && s.find_first_not_of("-0123456789") == std::string::npos);
    }
    Value number(std::mt19937 &random, std::string &keys, const std::string &op) const
    {
        const int n = op == "x^y" ? 2 + int(random() % 2) : int(random() % 100);
        keys = std::to_string(n);
        if (op == "x^y" || random() % 4) return { double(n), 0 };
        keys += " . 5";
        return { n + 0.5, 0 };
    }
    Value apply(const std::string &op, const Value &a, const Value &b) const
    {
        const bool exact = a.error == 0 && b.error == 0;
        if (op == "+") return Value::make(a.v + b.v, a.error + b.error, exact);
        if (op == "-") return Value::make(a.v - b.v, a.error + b.error, exact);
        if (op == "*") return Value::make(a.v * b.v, std::fabs(a.v) * b.error + std::fabs(b.v) * a.error, exact);
        if (op == "/") {
            if (b.nearZero()) return Value::failure();
            return Value::make(a.v / b.v, (a.error + std::fabs(a.v / b.v) * b.error) / std::fabs(b.v));
        }
        if (op == "x^y") {
            if (a.nearZero() || b.error != 0 || b.v != std::floor(b.v) || b.v < 0 || b.v > 9) throw Unsure();
            const double v = std::pow(a.v, b.v);
            return Value::make(v, std::fabs(v / a.v * b.v) * a.error);
        }
        throw std::logic_error(op);
    }
    Value call(const std::string &f, const Value &a) const
    {
        const double degree = std::acos(-1.0) / 180, x = a.v;
        if (f == "neg") return { -x, a.error };
        if (f == "x^2") return apply("*", a, a);
        if (f == "x^3") return apply("*", apply("*", a, a), a);
        if (f == "1/x") return apply("/", { 1, 0 }, a);
        if (f == "sqrt" || f == "inv x^2") {
            if (a.nearZero()) return { 0, 0 };
            return x < 0 ? Value::failure() : Value::make(std::sqrt(x), a.error / std::sqrt(x));
        }
        if (f == "inv x^3") {
            if (a.nearZero()) return { 0, 0 };
            return Value::make(std::cbrt(x), a.error / std::fabs(x) * std::fabs(std::cbrt(x)));
        }
        if (f == "ln" || f == "log") {
            if (a.nearZero() || x < 0) return Value::failure();
            return Value::make(f == "ln" ? std::log(x) : std::log10(x), a.error / x + DBL_EPSILON);
        }
        if (f == "sin" || f == "cos") {
            if (std::fabs(x) > 1e6) throw Unsure();
            return Value::make(f == "sin" ? std::sin(x * degree) : std::cos(x * degree),
                               a.error * degree + (std::fabs(x * degree) + 1) * DBL_EPSILON);
        }
        if (f == "int") {
            if (std::fabs(x) > 9e15 || (a.error != 0 && std::fabs(x - std::round(x)) <= 1000 * a.error)) throw Unsure();
            return { std::trunc(x), 0 };
        }
        throw std::logic_error(f);
    }
};

struct Integer {
    uint64_t v = 0;
    bool     failed = false;
    int      base = 16;

    static Integer failure() { return { 0, true, 16 }; }
    bool shownAs(const std::string &shown) const { return shown == text(); }
    std::string text() const
    {
        if (failed) return "Error";
        std::string s;
        uint64_t n = v;
        do s.insert(s.begin(), "0123456789ABCDEF"[n % base]); while (n /= base);
        return s;
    }
};

// Hex, Oct and Bin: no sign, everything is cut to the size
struct IntegerMode {
    using Value = Integer;
    std::vector<std::vector<std::string>> operators {
        { "or", "xor" }, { "and" }, { "+", "-" }, { "*", "/", "mod", "lsh", "inv lsh" } };
    std::vector<std::string> functions { "not", "neg", "x^2", "x^3" };
    std::string setup;
    bool percent = false, parentheses = true;
    int base;
    uint64_t mask;

    IntegerMode(const std::string &baseKey, int base, const std::string &sizeKey, int bits)
        : setup(baseKey + " " + sizeKey), base(base), mask(bits == 64 ? ~uint64_t(0) : (uint64_t(1) << bits) - 1) {}

    Value zero() const { return make(0); }
    Value read(const std::string &s) const
    {
        if (s.empty() || s.find_first_not_of("0123456789ABCDEF") != std::string::npos) throw std::logic_error("not a number: " + s);
        return make(std::strtoull(s.c_str(), nullptr, base));
    }
    bool whole(const Value &) const { return true; }
    bool bits(const Value &a, uint64_t *b) const { *b = a.v; return !a.failed; }
    // Is there room for one more digit?
    bool fits(const Value &v, int digit) const { return v.v <= (mask - uint64_t(digit)) / uint64_t(base); }
    Value make(uint64_t v) const { return { v & mask, false, base }; }
    Value number(std::mt19937 &random, std::string &keys, const std::string &op) const
    {
        const bool shift = op == "lsh" || op == "inv lsh";
        const Value n = make(shift ? random() % 80 : random() % 4 ? random() % 256 : 0 - uint64_t(random() % 256));
        keys.clear();
        for (char c : n.text()) keys += std::string(keys.empty() ? "" : " ") + c;
        return n;
    }
    Value apply(const std::string &op, const Value &a, const Value &b) const
    {
        if (op == "or")  return make(a.v | b.v);
        if (op == "xor") return make(a.v ^ b.v);
        if (op == "and") return make(a.v & b.v);
        if (op == "+")   return make(a.v + b.v);
        if (op == "-")   return make(a.v - b.v);
        if (op == "*")   return make(a.v * b.v);
        if (op == "/" || op == "mod") {
            if (b.v == 0) return Value::failure();
            return make(op == "/" ? a.v / b.v : a.v % b.v);
        }
        if (b.v > 63) return make(0);
        return make(op == "lsh" ? a.v << b.v : a.v >> b.v);
    }
    Value call(const std::string &f, const Value &a) const
    {
        if (f == "neg") return make(0 - a.v);
        if (f == "not") return make(~a.v);
        return make(f == "x^2" ? a.v * a.v : a.v * a.v * a.v);
    }
};

// Calculates an expression from the history
template <class Mode> class Reader {
    using Value = typename Mode::Value;
    const Mode       &m_mode;
    const std::string m_text;
    size_t            m_pos = 0;

    bool take(const std::string &s)
    {
        if (m_text.compare(m_pos, s.size(), s) != 0) return false;
        m_pos += s.size();
        return true;
    }
    Value operand()
    {
        static const struct { const char *text, *key; } functions[] = {
            { "sqrt(", "inv x^2" }, { "cbrt(", "inv x^3" }, { "sqr(", "x^2" }, { "cube(", "x^3" }, { "1/(", "1/x" },
            { "negate(", "neg" }, { "ln(", "ln" }, { "log(", "log" }, { "sin(", "sin" }, { "cos(", "cos" }, { "int(", "int" }, { "not(", "not" } };
        for (const auto &f : functions)
            if (take(f.text)) { const Value v = level(0); close(); return m_mode.call(f.key, v); }
        if (take("(")) { const Value v = level(0); close(); return v; }
        const size_t end = std::min(m_text.find_first_of(" )%", m_pos), m_text.size());
        const Value v = m_mode.read(m_text.substr(m_pos, end - m_pos));
        m_pos = end;
        return v;
    }
    void close() { if (!take(")")) throw std::logic_error("no ) in " + m_text); }
    bool at(char c) const { return m_pos < m_text.size() && m_text[m_pos] == c; }
    Value level(size_t n)
    {
        if (n == m_mode.operators.size()) return operand();
        const std::vector<std::string> &all = m_mode.operators[n];
        const bool sign = (at('-') || at('+')) && std::find(all.begin(), all.end(), "-") != all.end();     // -3 ^ 2 is 0 - 3 ^ 2
        Value v = sign ? m_mode.zero() : level(n + 1);
        if (sign) {
            const std::string op = take("-") ? "-" : (take("+"), "+");
            const Value x = level(n + 1);
            v = m_mode.apply(op, v, take("%") ? m_mode.zero() : x);         // a percentage of 0
        }
        for (bool found = true; found;) {
            found = false;
            for (const std::string &op : m_mode.operators[n]) {
                const std::string sign = op == "x^y" ? "^" : op == "inv lsh" ? "Rsh" : op;
                std::string name = sign;
                if (name.size() > 1 && name[0] >= 'a') name[0] = char(name[0] - 'a' + 'A');
                if (!take(" " + name + " ")) continue;
                Value x = level(n + 1);
                if (take("%")) x = m_mode.apply("/", op == "+" || op == "-" ? m_mode.apply("*", v, x) : x, m_mode.read("100"));
                v = m_mode.apply(op, v, x);
                found = true;
                break;
            }
        }
        return v;
    }
public:
    Reader(const Mode &mode, std::string text) : m_mode(mode), m_text(std::move(text)) {}
    Value value()
    {
        const Value v = level(0);
        if (m_pos != m_text.size()) throw std::logic_error("cannot read " + m_text.substr(m_pos) + " in " + m_text);
        return v;
    }
};

template <class Mode> class Session {
    using Value = typename Mode::Value;
    struct Key { std::string keys; bool checked; Value shown; bool calculated; };

    const Mode       &m_mode;
    std::mt19937     &m_random;
    std::vector<Key>  m_keys;
    std::string       m_log;
    Value             m_result {}, m_memory {};
    bool              m_hasResult = false, m_hasMemory = false, m_failed = false;
    int               m_nesting = 0;
    std::string       m_repeat;             // what the next "=" repeats: the last operation outside parentheses
    Value             m_repeated {};
    bool              m_operated = false;   // this calculation has an operation outside parentheses

    bool chance(int n) { return m_random() % unsigned(n) == 0; }
    const std::string &any(const std::vector<std::string> &list) { return list[m_random() % list.size()]; }

    void key(const std::string &keys) { m_keys.push_back({ keys, false, {}, false }); }
    Value key(const std::string &keys, Value v)
    {
        if (v.failed) m_failed = true;
        v.failed = m_failed;                // an error stays until C
        m_keys.push_back({ keys, true, v, false });
        return v;
    }
    // The calculator finds the error at the next key, which is when it runs the operation
    Value apply(const std::string &op, const Value &a, const Value &b)
    {
        if (m_failed) return a;
        const Value v = m_mode.apply(op, a, b);
        if (m_nesting == 0) { m_repeat = op; m_repeated = b; m_operated = true; }
        if (v.failed) m_failed = true;
        return v;
    }

    Value number(const std::string &op)
    {
        std::string keys;
        if (!m_failed && chance(15)) { m_mode.number(m_random, keys, op); key(keys); key("ce"); }        // a wrong number, corrected
        const Value v = m_mode.number(m_random, keys, op);
        if (chance(20)) {                                                                               // all of it deleted: 0
            for (size_t n = splitKeys(keys).size(); n > 0; n--) keys += " back";
            return key(keys, m_mode.zero());
        }
        if (chance(15) && v.v != 0 && m_mode.fits(v, 1)) { key(keys + " 1"); return key("back", v); }
        if (chance(8) && clicked(v, &keys)) return key(keys, v);
        if (!m_mode.fits(v, 0)) keys += " 0";       // not accepted
        return key(keys, v);
    }

    // The same number made of bits: out of a typed 0 or of the number that is on the display after an operator or "("
    bool clicked(const Value &v, std::string *keys)
    {
        uint64_t from = 0, to = 0;
        if (m_failed || !m_mode.whole(v) || !m_mode.bits(v, &to)) return false;
        const Key *last = m_keys.empty() ? nullptr : &m_keys.back();
        const bool shown = last && last->checked && (last->keys == "(" || isOperator(last->keys)) && !chance(3);
        if (shown && !m_mode.bits(last->shown, &from)) return false;
        std::vector<int> flips;
        for (int n = 0; n < 64; n++) if ((from ^ to) >> n & 1) flips.push_back(n);
        if (flips.empty()) flips = { 5, 5 };                        // the number is there already, but nobody has entered it
        std::shuffle(flips.begin(), flips.end(), m_random);
        *keys = shown ? "" : "0";
        for (int n : flips) *keys += " @" + std::to_string(n);
        s_clicked++;
        return true;
    }
    bool isOperator(const std::string &key) const
    {
        for (const auto &level : m_mode.operators) if (std::find(level.begin(), level.end(), key) != level.end()) return true;
        return false;
    }

    Value operand(int depth, const std::string &op)
    {
        Value v;
        if (op == "x^y" || op == "lsh" || op == "inv lsh") return number(op);
        if (depth > 0 && m_mode.parentheses && chance(3)) {
            v = inParentheses(depth);
        } else if (m_hasMemory && chance(6))
            v = key("mr", m_memory);
        else
            v = number(op);
        return modified(v);
    }

    Value inParentheses(int depth)
    {
        // nothing typed after "(": it begins with 0, or with the last result if no operator is before it
        const bool first = std::all_of(m_keys.begin(), m_keys.end(), [](const Key &k) { return k.keys == "("; });
        const Value begin = first && m_hasResult ? m_result : m_mode.zero();
        key("(", begin);
        m_nesting++;
        const Value v = chance(4) ? level(0, depth - 1, &begin) : level(0, depth - 1);
        m_nesting--;
        if (m_nesting == 0) m_repeat.clear();
        return key(")", v);
    }

    // Is there a number for "(" to multiply? Not after "=", "(" and Back that has deleted all of it
    bool multiplies() const
    {
        bool negated = false;                       // which gives a number after "=" and "(", but 0 has no sign
        for (auto k = m_keys.rbegin(); k != m_keys.rend(); ++k) {
            if (k->keys == "neg") negated = negated || k->shown.v != 0;
            else if (k->keys != "ms" && k->keys != "m+") return k->keys == "(" ? negated : k->keys.find(" back") == std::string::npos;
        }
        return negated;
    }

    // Functions and memory after a number or ")"
    Value modified(Value v)
    {
        while (chance(5)) {
            const std::string &f = any(m_mode.functions);
            v = key(f, m_failed ? v : m_mode.call(f, v));
        }
        if (!m_failed && v.v != 0 && chance(12)) {
            key("ms", v);
            m_memory = v;
            m_hasMemory = true;
        } else if (!m_failed && m_hasMemory && chance(12)) {
            key("m+", v);
            m_memory = m_mode.apply("+", m_memory, v);
            m_hasMemory = m_memory.v != 0;
        }
        return v;
    }

    Value level(size_t n, int depth, const Value *begin = nullptr)
    {
        if (n == m_mode.operators.size()) return begin ? modified(*begin) : operand(depth, "");
        Value v = level(n + 1, depth, begin);
        while (chance(n == 0 ? 2 : 4)) {
            const std::string op = any(m_mode.operators[n]);
            if (op == "*" && depth > 0 && m_mode.parentheses && multiplies() && chance(3)) {        // 2 ( 3 )
                v = apply(op, v, modified(inParentheses(depth)));
                continue;
            }
            if (chance(12)) {               // a wrong operator first, replaced by the next one
                const size_t wrong = n + m_random() % (m_mode.operators.size() - n);
                key(any(m_mode.operators[wrong]));
            }
            key(op, v);
            if (m_mode.percent && chance(6)) v = percent(op, v);
            else if (op == "lsh" || op == "inv lsh" || op == "x^y") v = apply(op, v, number(op));
            else v = apply(op, v, level(n + 1, depth));
        }
        return v;
    }

    Value percent(const std::string &op, const Value &v)
    {
        const Value hundred { 100, 0 }, x = number(op);
        if (m_failed) { key("%", v); return v; }
        if (op == "+" || op == "-") return apply(op, v, key("%", m_mode.apply("/", m_mode.apply("*", v, x), hundred)));
        const Value share = m_mode.apply("/", x, hundred);
        const Value result = key("%", share.v == 0 && op == "/" ? Value::failure() : m_mode.apply(op, v, share));
        m_repeat.clear();                   // 200 * 10 % = stays 20
        m_operated = true;
        return result;
    }

    // The history has the calculation, and it gives the same number when it is done again
    bool recorded(const Key &k)
    {
        if (core_history_count() == 0) {
            if (k.shown.failed || !k.calculated) return true;
            m_log += "= -> not in the history";
            return false;
        }
        const std::string text = core_history_expression(0), result = core_history_result(0);
        s_read++;
        bool same = !k.shown.failed && k.shown.shownAs(result);
        try { same = same && Reader<Mode>(m_mode, text).value().shownAs(result); }
        catch (const Unsure &) { s_read--; }
        catch (const std::logic_error &e) { same = false; m_log += e.what(); }
        if (!same) m_log += "= -> in the history: " + text + " = " + result;
        return same;
    }

    bool press()
    {
        for (const Key &k : m_keys) {
            m_log += k.keys + " ";
            if (k.keys == "=") core_history_clear();
            for (const std::string &s : splitKeys(k.keys)) core_press(keyId(s));
            if (k.keys == "=" && !recorded(k)) return false;
            if (k.checked && !k.shown.shownAs(core_display())) {
                m_log += "-> " + std::string(core_display()) + ", not " + k.shown.text();
                return false;
            }
        }
        m_keys.clear();
        return true;
    }

public:
    static int s_read;                      // calculations read back from the history
    static int s_clicked;                   // numbers made of bits
    Session(const Mode &mode, std::mt19937 &random) : m_mode(mode), m_random(random) {}
    const std::string &log() const { return m_log; }

    // false: a wrong number on the display. A calculation the model is not sure of is replaced by another one
    bool run(int layout, int *calculations)
    {
        prepare();
        core_set_layout(layout);
        if (!m_mode.setup.empty()) { key(m_mode.setup); if (!press()) return false; }
        for (int i = 0, attempts = 0; i < 6 && attempts < 30; attempts++) {
            const Session before = *this;
            try {
                m_operated = false;
                Value v = level(0, 2, m_hasResult && chance(3) ? &before.m_result : nullptr);
                if (chance(4))                                      // "=" closes the parentheses
                    while (m_keys.size() > 1 && m_keys.back().keys == ")") m_keys.pop_back();
                for (int again = 0; again == 0 || chance(3); again++) {
                    // "5 + 3 =", then "7 =" gives 10
                    const bool calculated = m_operated || !m_repeat.empty();
                    if (!m_repeat.empty() && !m_operated) v = apply(std::string(m_repeat), v, Value(m_repeated));
                    m_operated = false;
                    v = key("=", v);
                    m_keys.back().calculated = calculated;
                }
                m_result = v;
            } catch (const Unsure &) {
                m_keys.clear();
                m_result = before.m_result;
                m_memory = before.m_memory;
                m_hasMemory = before.m_hasMemory;
                m_failed = false;
                m_nesting = 0;
                m_repeat = before.m_repeat;
                m_repeated = before.m_repeated;
                continue;
            }
            i++;
            if (!press()) return false;
            ++*calculations;
            m_hasResult = !m_failed;
            if (m_failed || chance(8)) {
                const bool entry = m_failed && chance(2);           // CE is enough after an error
                m_failed = false;
                key(entry ? "ce" : "c", m_mode.zero());
                if (!press()) return false;
                m_repeat.clear();
                m_hasResult = false;
            }
        }
        return true;
    }
};

}

template <class Mode> int Session<Mode>::s_read = 0;
template <class Mode> int Session<Mode>::s_clicked = 0;

template <class Mode> static void check(const Mode &mode, int layout, int sessions)
{
    std::mt19937 random(1);
    int calculations = 0;
    std::vector<std::string> wrong;
    for (int i = 0; i < sessions; i++) {
        Session<Mode> session(mode, random);
        if (session.run(layout, &calculations)) continue;
        wrong.push_back(session.log());
    }
    std::sort(wrong.begin(), wrong.end(), [](const auto &a, const auto &b) { return a.size() < b.size(); });
    for (size_t i = 0; i < wrong.size() && i < 10; i++) FAIL_CHECK(wrong[i]);       // the shortest are the clearest
    CHECK(Session<Mode>::s_read > calculations / 2);
    CHECK(Session<Mode>::s_clicked > sessions / 2);
    CHECK(calculations > sessions * 5);         // the model must not give up too often
    std::printf("  %d calculations in %d sessions, wrong sessions: %d, read from the history: %d, numbers made of bits: %d\n",
                calculations, sessions, int(wrong.size()), Session<Mode>::s_read, Session<Mode>::s_clicked);
    Session<Mode>::s_read = Session<Mode>::s_clicked = 0;
}

TEST_CASE("standard mode")   { check(DecimalMode(false), LAYOUT_STANDARD, 1000); }
TEST_CASE("scientific mode") { check(DecimalMode(true), LAYOUT_SCIENTIFIC, 1000); }

TEST_CASE("integer modes")
{
    check(IntegerMode("hex", 16, "qword", 64), LAYOUT_SCIENTIFIC, 500);
    check(IntegerMode("hex", 16, "dword", 32), LAYOUT_SCIENTIFIC, 500);
    check(IntegerMode("oct", 8, "word", 16), LAYOUT_SCIENTIFIC, 500);
    check(IntegerMode("bin", 2, "byte", 8), LAYOUT_SCIENTIFIC, 500);
}

// ---------- the expression line ----------

static std::string withoutSpaces(std::string s)
{
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    return s;
}

// A valid expression of numbers, + - * / and parentheses, also with a sign at the beginning, one key after another
static void typeExpression(std::mt19937 &random, int depth, std::vector<std::string> *keys)
{
    if (random() % 4 == 0) keys->push_back(random() % 4 ? "-" : "+");
    do {
        if (depth > 0 && random() % 3 == 0) {
            keys->push_back("(");
            typeExpression(random, depth - 1, keys);
            keys->push_back(")");
        } else
            for (char c : std::to_string(random() % 999 + 1)) keys->push_back(std::string(1, c));
        keys->push_back(std::string(1, "+-*/"[random() % 4]));
    } while (random() % 3);
    keys->pop_back();
}

TEST_CASE("the expression line shows what is typed, after every key")
{
    std::mt19937 random(1);
    prepare();
    core_set_layout(LAYOUT_SCIENTIFIC);
    for (int i = 0; i < 1500; i++) {
        std::vector<std::string> keys;
        std::string typed;
        typeExpression(random, 3, &keys);
        for (const std::string &k : keys) {
            core_press(keyId(k));
            typed += k;
            if (std::string(core_display()) == "Error") break;              // 5 / ( 2 - 2 ) *
            INFO(typed);
            REQUIRE(withoutSpaces(core_expression()) == typed);
        }
        core_press(IDC_BUTTON_EQU);
        INFO(typed);
        CHECK(withoutSpaces(core_expression()).compare(0, typed.size(), typed) == 0);
        core_press(IDC_BUTTON_CANC);
        CHECK(std::string(core_expression()) == "");
    }
}

// Is there an operation outside parentheses? Without one, "=" repeats the last operation
static bool operation(const std::string &line)
{
    int depth = 0, spaces = 0;
    for (char c : line) {
        depth += (c == '(') - (c == ')');
        spaces += c == ' ' && depth == 0;
    }
    return spaces > 1 || depth > 0;                                         // "2 + 3", but not "sin rad(3)"; or "(3"
}

// Keys in any order, also senseless ones: "=" must calculate exactly what the line says
TEST_CASE("the expression line says what = will calculate")
{
    static const char *const keys[] = {
        "0", "1", "2", "3", "5", "7", "9", "1", "2", "4", ".", "+", "-", "*", "/", "+", "-", "*", "/", "(", ")", "(", ")", "=", "=", "=",
        "%", "neg", "back", "back", "back", "ce", "c", "sqrt", "x^2", "1/x", "sin", "inv", "pi", "ms", "mr", "m+", "mc", "x^y", "mod", "hex", "dec", "oct",
        "byte", "qword", "int", "exp", "fe", "rad", "deg", "n!", "ln", "and", "or", "lsh", "not", "A", "dat", "ave", "hyp",
        "@0", "@1", "@2", "@5", "@31", "@63" };
    std::mt19937 random(1);
    const DecimalMode mode(true);
    int exact = 0, begins = 0, errors = 0, read = 0;
    for (int i = 0; i < 7000; i++) {
        prepare();
        core_set_layout(random() % 3 ? LAYOUT_SCIENTIFIC : LAYOUT_STANDARD);
        core_stat_open(1);
        std::string log;
        for (int n = int(random() % 22) + 4; n > 0; n--) {
            const std::string before = core_expression();
            const bool wasError = std::string(core_display()) == "Error";
            const std::string k = wasError && random() % 2 ? "ce" : keys[random() % (sizeof(keys) / sizeof(keys[0]))];
            core_history_clear();
            core_press(keyId(k));
            log += k + " ";
            const std::string after = core_expression();
            const bool error = std::string(core_display()) == "Error";
            INFO(log << "-> [" << before << "], then [" << after << "] " << core_display());

            CHECK(after.find("Error") == std::string::npos);
            CHECK(after.find("  ") == std::string::npos);
            CHECK((after.empty() || (after.front() != ' ' && after.back() != ' ')));
            if (wasError && error) CHECK(after == before);
            if (error) errors++;
            if (k != "=" || wasError) continue;

            if (core_history_count()) {
                const std::string text = core_history_expression(0);
                CHECK(text + " =" == after);
                if (core_history_base(0) == IDC_RADIO_DEC) try {            // and the result is that of the text
                    const bool same = Reader<DecimalMode>(mode, text).value().shownAs(core_history_result(0));
                    CHECK(same);
                    read++;
                } catch (const Unsure &) {
                } catch (const std::logic_error &) {}                       // a function or a number that the model cannot read
            }
            if (before.empty() || (before.size() > 2 && before.compare(before.size() - 2, 2, " =") == 0)) continue;     // "=" again
            const int open = int(std::count(before.begin(), before.end(), '(') - std::count(before.begin(), before.end(), ')'));
            const char last = before.back();
            const bool operand = !std::strchr("+-*/^(", last) && !std::islower(static_cast<unsigned char>(last));       // not after Mod, yroot
            if (operand && operation(before)) {
                CHECK(after == before + std::string(size_t(open), ')') + " =");
                exact++;
            } else {                                                        // 5 + =, or 5 = repeats: 5 + 3; -5 = repeats: (-5) ^ 3
                const size_t at = after.compare(0, 2, "(-") == 0 && before[0] == '-' ? 1 : 0;
                CHECK(after.compare(at, before.size(), before) == 0);
                begins++;
            }
        }
    }
    CHECK(exact > 1000);
    CHECK(begins > 1000);
    CHECK(errors > 1000);
    CHECK(read > 500);
    std::printf("  = after a complete line: %d, after an incomplete one: %d, calculated again: %d, errors: %d\n", exact, begins, read, errors);
}

// ---------- reverse Polish notation ----------

// Calculates "200 10 % 3 * +" from the history. The percent leaves the number that it was taken of, as in the calculators of HP
template <class Mode> static typename Mode::Value readPostfix(const Mode &mode, const std::string &text)
{
    using Value = typename Mode::Value;
    static const std::map<std::string, std::string> functions = {
        { "sqrt", "inv x^2" }, { "cbrt", "inv x^3" }, { "sqr", "x^2" }, { "cube", "x^3" }, { "1/x", "1/x" }, { "+/-", "neg" },
        { "ln", "ln" }, { "log", "log" }, { "sin", "sin" }, { "cos", "cos" }, { "int", "int" }, { "not", "not" } };
    static const std::map<std::string, std::string> operators = {
        { "+", "+" }, { "-", "-" }, { "*", "*" }, { "/", "/" }, { "^", "x^y" }, { "Mod", "mod" }, { "And", "and" }, { "Or", "or" }, { "Xor", "xor" },
        { "Lsh", "lsh" }, { "Rsh", "inv lsh" }, { "%", "%" } };
    std::vector<Value> stack;
    for (const std::string &word : split(text, ' ')) {
        const auto f = functions.find(word), op = operators.find(word);
        if (f != functions.end()) {
            if (stack.empty()) throw std::logic_error("nothing before " + word + " in " + text);
            stack.back() = mode.call(f->second, stack.back());
        } else if (op != operators.end()) {
            if (stack.size() < 2) throw std::logic_error("no two numbers before " + word + " in " + text);
            const Value x = stack.back(), y = stack[stack.size() - 2];
            if (word == "%") { stack.back() = mode.apply("/", mode.apply("*", y, x), mode.read("100")); continue; }
            stack.pop_back();
            stack.back() = mode.apply(op->second, y, x);
        } else
            stack.push_back(mode.read(word));
    }
    if (stack.empty()) throw std::logic_error("no number in " + text);
    return stack.back();
}

// What is seen is what is calculated: the numbers on the screen after a key follow from those before it, in every base and size.
// The model knows only them, and whether the next number pushes them up
class RpnSession {
    std::mt19937 &m_random;
    std::string   m_log;
    std::string   m_stack[4];                   // as shown: X, Y, Z, T
    std::string   m_memory = "0";
    bool          m_lift = false, m_otherSizes = false;
    int           m_base = 10, m_bits = 64;

    bool chance(int n) { return m_random() % unsigned(n) == 0; }
    std::string any(const std::vector<std::string> &list) { return list[m_random() % list.size()]; }
    void press(const std::string &keys)
    {
        m_log += keys + " ";
        for (const std::string &s : splitKeys(keys)) core_press(keyId(s));
    }
    static std::string x()
    {
        char text[1100];
        core_copy_text(text, sizeof(text));
        return text;
    }
    void look()
    {
        m_stack[0] = x();
        for (int i = 0; i < 3; i++) m_stack[i + 1] = core_stack(i);
    }

    template <class Mode> bool compare(const Mode &mode, const typename Mode::Value *want)
    {
        look();
        for (int i = 0; i < 4; i++) {
            if (want[i].shownAs(m_stack[i])) continue;
            m_log += "-> " + std::string(1, "XYZT"[i]) + " is " + m_stack[i] + ", not " + want[i].text();
            return false;
        }
        for (int i = 0; i < core_history_count() && !m_otherSizes; i++) {       // the lines do not say the size
            if (core_history_base(i) != (m_base == 10 ? int(IDC_RADIO_DEC) : m_base == 16 ? int(IDC_RADIO_HEX) : m_base == 8 ? int(IDC_RADIO_OCT) : int(IDC_RADIO_BIN))) continue;
            const std::string text = core_history_expression(i), result = core_history_result(i);
            try {
                if (!readPostfix(mode, text).shownAs(result)) { m_log += "-> in the history: " + text + " = " + result; return false; }
                s_read++;
            } catch (const Unsure &) {
            } catch (const std::logic_error &e) { m_log += std::string("-> ") + e.what(); return false; }
        }
        return true;
    }

    template <class Mode> bool step(const Mode &mode, const std::vector<std::string> &operators, const std::vector<std::string> &functions)
    {
        using Value = typename Mode::Value;
        Value v[4];
        for (int i = 0; i < 4; i++) v[i] = m_stack[i] == "Error" ? Value::failure() : mode.read(m_stack[i]);        // no such number in this base
        const Value before[4] = { v[0], v[1], v[2], v[3] }, memory = mode.read(m_memory);
        auto apply = [&](const std::string &op, const Value &a, const Value &b) { return a.failed || b.failed ? Value::failure() : mode.apply(op, a, b); };
        auto push = [&](const Value &x) {
            if (m_lift) { v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; }
            v[0] = x;
            m_lift = true;
        };
        std::string keys;
        const bool lift = m_lift;
        switch (m_random() % 16) {
        case 0: case 1: case 2: case 3: {
            const Value n = mode.number(m_random, keys, "");
            press("inv inv");                       // the number before is finished
            if (chance(10)) { press(keys); press("ce"); if (m_lift) { v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; } m_lift = false; }       // a wrong one, corrected
            push(n);
            if (chance(8) && n.v != 0) { keys += " neg"; v[0] = mode.call("neg", n); }
            break;
        }
        case 4: case 5: keys = "enter"; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; m_lift = false; break;
        case 6: keys = "swap"; std::swap(v[0], v[1]); m_lift = true; break;
        case 7: keys = "drop"; v[0] = v[1]; v[1] = v[2]; v[2] = v[3]; v[3] = mode.zero(); m_lift = true; break;
        case 8: keys = any(functions); v[0] = mode.call(keys, v[0]); m_lift = true; break;
        case 9:
            if (chance(2)) { keys = "ms"; m_memory = m_stack[0]; m_lift = true; }
            else           { keys = "mr"; push(memory); }
            break;
        case 10:
            if (m_base == 10) { keys = "%"; v[0] = apply("/", apply("*", v[1], v[0]), mode.read("100")); m_lift = true; break; }
            keys = "ce"; v[0] = mode.zero(); m_lift = false;
            break;
        default:
            keys = any(operators);
            v[0] = apply(keys, v[1], v[0]);
            v[1] = v[2]; v[2] = v[3];
            m_lift = true;
        }
        press(keys);
        if (v[0].failed) {                          // everything stays in its place, and CE brings the number back
            if (std::string(core_display()) != "Error") { m_log += "-> no error"; return false; }
            press("ce");
            m_lift = lift;
            s_errors++;
            return compare(mode, before);
        }
        return compare(mode, v);
    }

public:
    static int s_read, s_errors, s_tooLarge;
    explicit RpnSession(std::mt19937 &random) : m_random(random) {}
    const std::string &log() const { return m_log; }
    bool run()
    {
        prepare();
        core_set_layout(LAYOUT_RPN);
        press("mc");
        look();
        for (int i = 0; i < 25; i++) {
            try {
                bool right = true;
                const IntegerMode integers(m_base == 16 ? "hex" : m_base == 8 ? "oct" : "bin", m_base, "", m_bits);
                if (m_base == 10) right = step(DecimalMode(true), { "+", "-", "*", "/", "+", "-", "*", "/", "x^y" }, { "x^2", "x^3", "neg", "ln", "log", "sin", "cos", "int", "inv x^2", "inv x^3", "1/x" });
                else              right = step(integers, { "or", "xor", "and", "+", "-", "*", "/", "mod", "lsh", "inv lsh" }, integers.functions);
                if (!right) return false;
            } catch (const Unsure &) { return true; }                   // rounding decides
        }
        return true;
    }
    // Numbers of one base used in another one
    bool runMixed()
    {
        static const struct { const char *key; int bits; } sizes[] = { { "qword", 64 }, { "dword", 32 }, { "word", 16 }, { "byte", 8 } };
        size_t size = m_random() % 4;
        m_otherSizes = chance(2);
        prepare();
        core_set_layout(LAYOUT_RPN);
        press("mc");
        look();
        for (int i = 0; i < 30; i++) {
            if (m_base == 10 && chance(12)) {
                press("inv inv 2 exp 70 inv inv");  // Hex does not have such a number
                m_lift = true;
                look();
            }
            if (chance(6)) {
                static const struct { const char *key; int base; } bases[] = { { "hex", 16 }, { "oct", 8 }, { "bin", 2 }, { "dec", 10 } };
                const auto &b = bases[m_random() % 4];
                press(b.key);
                if (std::string(core_display()) == "Error") {               // there is no such number; CE brings it back with its base
                    const std::vector<std::string> before(m_stack, m_stack + 4);
                    press("ce");
                    look();
                    if (before != std::vector<std::string>(m_stack, m_stack + 4)) { m_log += "-> not as before"; return false; }
                    s_tooLarge++;
                } else {
                    if (m_otherSizes) size = m_random() % 4;
                    if (b.base != 10) { press(sizes[size].key); m_bits = sizes[size].bits; }
                    m_base = b.base;
                    m_lift = true;
                    press("ms");                    // the memory has its own base; this one is known
                    look();
                    m_memory = m_stack[0];
                }
            }
            try {
                const IntegerMode integers("", m_base, "", m_bits);
                const bool right = m_base == 10 ? step(DecimalMode(true), { "+", "-", "*", "/" }, { "neg", "int" })
                                                : step(integers, { "or", "xor", "and", "+", "-", "*", "/", "mod", "lsh", "inv lsh" }, integers.functions);
                if (!right) return false;
            } catch (const Unsure &) { return true; }
        }
        return true;
    }
};
int RpnSession::s_read = 0;
int RpnSession::s_errors = 0;
int RpnSession::s_tooLarge = 0;

TEST_CASE("reverse Polish notation: what is seen is what is calculated")
{
    for (const bool mixed : { false, true }) {
        std::mt19937 random(1);
        std::vector<std::string> wrong;
        for (int i = 0; i < 2500; i++) {
            RpnSession session(random);
            if (!(mixed ? session.runMixed() : session.run())) wrong.push_back(session.log());
        }
        std::sort(wrong.begin(), wrong.end(), [](const auto &a, const auto &b) { return a.size() < b.size(); });
        for (size_t i = 0; i < wrong.size() && i < 8; i++) FAIL_CHECK(wrong[i]);
        std::printf("  %s: wrong sessions: %d, read from the history: %d, errors: %d\n", mixed ? "mixed bases" : "decimal", int(wrong.size()), RpnSession::s_read, RpnSession::s_errors);
        CHECK(RpnSession::s_read > 5000);
        CHECK(RpnSession::s_errors > 100);
        RpnSession::s_read = RpnSession::s_errors = 0;
    }
    std::printf("  too large for another base: %d\n", RpnSession::s_tooLarge);
    CHECK(RpnSession::s_tooLarge > 50);
}
