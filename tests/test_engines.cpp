// The new engine (Ratpack) against the original ReactOS engine (double) on random key presses.
// They share the button logic, so the numbers must agree within double precision.
// Both define the same functions, so each one lives in a program of its own (runner.c).
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>

static std::vector<std::string> play(const std::string &program, const std::string &input)
{
    const std::string in = "test_engines.in", out = "test_engines.out";     // in the build directory
    std::ofstream(in, std::ios::binary) << input;
    std::string command = "\"" + program + "\" < " + in + " > " + out;
#ifdef _WIN32
    command = '"' + command + '"';                      // cmd.exe drops the outer quotes
#endif
    const int code = std::system(command.c_str());
    std::ostringstream text;
    text << std::ifstream(out, std::ios::binary).rdbuf();
    std::remove(in.c_str());
    std::remove(out.c_str());
    INFO(program);
    REQUIRE(code == 0);
    return split(text.str(), '\n');
}

// ReactOS divides and shifts these as negative numbers, Calc32 has no sign in Hex, Oct and Bin
static bool from2to63(const std::string &s)
{
    return (s.size() == 16 && s[0] >= '8') || (s.size() == 22 && s[0] == '1') || s.size() == 64;
}

TEST_CASE("Ratpack against the ReactOS engine")
{
    std::uint32_t seed = 1;
    auto rnd = [&seed](size_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % std::uint32_t(n); };

    const std::vector<int> ops = { IDC_BUTTON_ADD, IDC_BUTTON_SUB, IDC_BUTTON_MULT, IDC_BUTTON_DIV };
    const std::vector<int> sci = { IDC_BUTTON_SIN, IDC_BUTTON_COS, IDC_BUTTON_TAN, IDC_BUTTON_LN, IDC_BUTTON_LOG, IDC_BUTTON_Xe2,
        IDC_BUTTON_Xe3, IDC_BUTTON_RX, IDC_BUTTON_INT, IDC_BUTTON_PI, IDC_CHECK_INV, IDC_CHECK_HYP, IDC_BUTTON_XeY, IDC_BUTTON_MOD,
        IDC_BUTTON_LEFTPAR, IDC_BUTTON_RIGHTPAR, IDC_RADIO_RAD, IDC_RADIO_DEG, IDC_RADIO_GRAD, IDC_BUTTON_AND, IDC_BUTTON_OR,
        IDC_BUTTON_XOR, IDC_BUTTON_LSH, IDC_BUTTON_NOT };
    const std::vector<int> hex = { IDC_BUTTON_AND, IDC_BUTTON_OR, IDC_BUTTON_XOR, IDC_BUTTON_LSH, IDC_BUTTON_NOT, IDC_BUTTON_MOD, IDC_CHECK_INV,
        IDC_BUTTON_Xe2, IDC_BUTTON_LEFTPAR, IDC_BUTTON_RIGHTPAR, IDC_RADIO_QWORD, IDC_RADIO_DWORD, IDC_RADIO_WORD, IDC_RADIO_BYTE,
        IDC_RADIO_HEX, IDC_RADIO_OCT, IDC_RADIO_BIN, IDC_BUTTON_A, IDC_BUTTON_F };
    const std::vector<int> misc = { IDC_BUTTON_EQU, IDC_BUTTON_EQU, IDC_BUTTON_EQU, IDC_BUTTON_SIGN, IDC_BUTTON_BACK, IDC_BUTTON_DOT,
        IDC_BUTTON_MS, IDC_BUTTON_MR, IDC_BUTTON_MP, IDC_BUTTON_CE, IDC_BUTTON_CANC };
    const std::vector<int> digits = { IDC_BUTTON_0, IDC_BUTTON_1, IDC_BUTTON_2, IDC_BUTTON_3, IDC_BUTTON_4, IDC_BUTTON_5, IDC_BUTTON_6,
        IDC_BUTTON_7, IDC_BUTTON_8, IDC_BUTTON_9 };

    std::string in;
    const size_t N = 6000;
    for (size_t i = 0; i < N; i++) {
        const size_t kind = i % 3;                      // 0 standard, 1 functions, 2 integers in Hex
        in += kind == 0 ? "1;" : "0;";
        if (kind == 2) in += std::to_string(IDC_RADIO_HEX) + ' ';
        const int n = 4 + int(rnd(16));
        for (int k = 0, run = 0; k < n; k++) {
            const unsigned r = rnd(100);
            int id;
            if (r < 48 && run < 5) { id = digits[rnd(10)]; run++; }         // short numbers: exact in double
            else if (r < 50) { id = IDC_BIT_FIRST + int(rnd(kind == 2 ? 64 : 16)); run = 0; }
            else {
                run = 0;
                id = r < 72 ? ops[rnd(4)] : r < 88 ? misc[rnd(misc.size())]
                   : kind == 0 ? (rnd(2) ? IDC_BUTTON_PERCENT : IDC_BUTTON_SQRT)
                   : kind == 1 ? sci[rnd(sci.size())] : hex[rnd(hex.size())];
            }
            in += std::to_string(id) + ' ';
        }
        in += '\n';
    }
    const auto rat = play(RUNNER, in), ref = play(RUNNER_REACTOS, in), lines = split(in, '\n');
    REQUIRE(rat.size() > N);
    REQUIRE(ref.size() > N);

    int keys = 0;
    size_t dropped = 0, negative = 0, shifts = 0;
    for (size_t i = 0; i < N; i++) {
        const size_t kind = i % 3;
        const auto a = split(rat[i], '\t'), b = split(ref[i], '\t');
        REQUIRE(a.size() == b.size());
        const auto pressed = split(split(lines[i], ';')[1], ' ');
        bool sign = false, shift = false, far = false;  // far: a number from 64 on after Lsh
        int base = 10;
        double scale = 1;                               // largest number of the session: measures the loss in subtraction
        for (size_t k = 0; k + 1 < a.size(); k++) {
            const auto x = split(a[k], '|'), y = split(b[k], '|');
            double vx = 0, vy = 0;
            const bool okx = toDouble(x[0], &vx), oky = toDouble(y[0], &vy);
            const int id = std::atoi(pressed[k].c_str());
            base = id == IDC_RADIO_HEX ? 16 : id == IDC_RADIO_OCT ? 8 : id == IDC_RADIO_BIN ? 2 : base;
            if (kind == 2 && shift && std::strtoull(y[0].c_str(), nullptr, base) >= 64) far = true;
            if (id == IDC_BUTTON_LSH) shift = true;
            bool same = x[0] == y[0];
            if (!same && kind != 2 && okx && oky) {
                scale = std::fmax(scale, std::fmax(std::fabs(vx), std::fabs(vy)));
                same = std::fabs(vx - vy) <= 1e-9 * scale;
            }
            same = same && x[1] == y[1];
            if (same) { keys++; sign = sign || (kind == 2 && from2to63(y[0])); continue; }
            if (sign) { negative++; break; }
            if (far) { shifts++; break; }               // there "1 Lsh 40" is 1: the processor ignores the higher bits
            // from here the sessions may differ: double ran out of range or precision
            // (0 against 1e-17), or there is no power in Hex
            const bool limit = y[0] == "Error" && (kind == 2 || (okx && (std::fabs(vx) > 1e15 || scale > 1e15)));
            const bool lost  = scale > 1e15 || (x[0] == "Error") != (y[0] == "Error");
            if (limit || (lost && kind == 1)) { dropped++; break; }
            CAPTURE(lines[i], k + 1);
            CHECK(a[k] == b[k]);                        // one report per session
            break;
        }
    }
    WARN("sessions " << N << ", matching key presses " << keys << ", stopped at the limits of double " << dropped
         << ", at the sign in Hex " << negative << ", at a shift by 64 or more " << shifts);
    CHECK(shifts < N / 20);
    CHECK(negative < N / 20);
    CHECK(dropped < N / 20);
}
