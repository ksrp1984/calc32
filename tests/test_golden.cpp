// Comparison with a recording of the original ReactOS Calc (golden.txt) made under Wine.
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <cfloat>
#include <algorithm>
#include <cmath>
#include <fstream>

// libm versions differ in the last digit; everything else must match exactly
static bool same(const std::vector<std::string> &a, const std::vector<std::string> &b)
{
    if (a == b) return true;
    if (a.size() != 3 || b.size() != 3 || a[1] != b[1] || a[2] != b[2]) return false;
    auto number = [](std::string s, double *v) { s.erase(std::remove(s.begin(), s.end(), ','), s.end()); return toDouble(s, v); };
    double x = 0, y = 0;
    return number(a[0], &x) && number(b[0], &y) && std::fabs(x - y) <= 2e-14 * std::fmax(std::fabs(x), std::fabs(y));
}

TEST_CASE("recording of ReactOS Calc")
{
    if (FLT_EVAL_METHOD != 0) {
        SUCCEED("the recording was made without the additional digits that this processor (32-bit x86) keeps in double");
        return;
    }
    std::ifstream f(TEST_DATA "/golden.txt", std::ios::binary);
    REQUIRE(f);
    prepare(0);                                         // exact behaviour of the original
    int sessions = 0, presses = 0;
    for (std::string in, line; std::getline(f, in) && std::getline(f, line); sessions++) {
        const auto want = split(line, '\t');
        const size_t start = in.find(';');
        std::istringstream commands(in.substr(start + 1));
        core_reset();
        core_set_layout(std::stoi(in.substr(0, start)));
        size_t i = 0;
        for (std::string c; commands >> c; i++, presses++) {
            if (c[0] == 'G') core_set_grouping(!core_grouping());
            else if (c[0] == 'S') core_stat_open(1);
            else if (c[0] == 'K') {
                const auto k = split(c.substr(1), ',');
                core_convert(std::stoi(k.at(0)), std::stoi(k.at(1)), std::stoi(k.at(2)));
            } else core_press(std::stoi(c));
            const std::string got = std::string(core_display()) + '|' + core_paren() + '|' + core_memory();
            if (!same(split(got, '|'), split(want.at(i), '|'))) {
                CAPTURE(in, i + 1);
                CHECK(got == want[i]);                  // one report per session
                break;
            }
        }
    }
    WARN("sessions compared: " << sessions << ", key presses: " << presses);
    CHECK(sessions > 1000);
    calc_fixes = 1;
}
