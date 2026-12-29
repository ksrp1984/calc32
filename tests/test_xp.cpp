// Comparison with a recording of the Windows XP calculator (calc.exe 5.1.2600), see tools/xpdrive.c.
// xp.txt: "mode;keys", then the display after each key, separated by "|" (empty: not checked).
// Mode 2 is the scientific one, too, but the statistics of the session before stay: the recorder did not close their window.
// "a -> b": XP shows a, Calc32 deliberately shows b; the reasons are in docs/xp-comparison.md.
#include "catch_amalgamated.hpp"
#include "keys.h"
#include <fstream>

TEST_CASE("recording of the Windows XP calculator")
{
    std::ifstream f(TEST_DATA "/xp.txt", std::ios::binary);
    REQUIRE(f);
    prepare();
    int sessions = 0, compared = 0, same = 0;
    for (std::string in, line; std::getline(f, in) && std::getline(f, line); sessions++) {
        const auto want = split(line, '|'), keys = split(in.substr(2), ' ');
        REQUIRE(want.size() == keys.size());
        if (in[0] == '2') {
            for (const char *k : { "c", "mc", "c" }) core_press(keyId(k));
        } else {
            core_reset();
            core_set_layout(in[0] == '1' ? LAYOUT_SCIENTIFIC : LAYOUT_STANDARD);
        }
        for (size_t i = 0; i < keys.size(); i++) {
            if (keys[i] != "sta")   core_press(keyId(keys[i]));
            else if (in[0] != '2') core_stat_open(1);
            if (want[i].empty()) continue;
            const std::string got = core_display();
            compared++;
            if (got == want[i]) { same++; continue; }
            if (endsWith(want[i], " -> " + got)) continue;
            CAPTURE(in, i + 1);
            CHECK(got == want[i]);                      // one report per session
            break;
        }
    }
    WARN("sessions: " << sessions << ", results compared: " << compared << ", same as XP: " << same);
    CHECK(sessions > 6500);
    CHECK(compared > 32000);
}
