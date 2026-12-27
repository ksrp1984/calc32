// Calculations checked against known answers.
#include "catch_amalgamated.hpp"
#include "conv_table.h"
#include "keys.h"
#include <clocale>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

static void press(const std::string &keys) { for (const std::string &k : splitKeys(keys)) core_press(keyId(k)); }

static std::string run(int layout, const std::string &keys)
{
    prepare();                          // the tests run in random order
    core_set_layout(layout);
    core_stat_open(1);
    press(keys);
    return core_display();
}

static const int S = LAYOUT_STANDARD, I = LAYOUT_SCIENTIFIC;
static const struct { int layout; const char *keys, *expected; } known[] = {
    // standard mode
    { S, "2 + 2 =", "4." },               { S, "0.1 + 0.2 =", "0.3" },
    { S, "14 + 14 + 6.3 + 6.3 =", "40.6" }, { S, "1 / 3 * 3 =", "1." },
    { S, "7 - 10 =", "-3." },             { S, "2 + 2 * 2 =", "6." },
    { S, "5 + = =", "15." },              { S, "2 * 3 = = =", "54." },
    { S, "5 + * 3 =", "15." },            { S, "1 / 0 =", "Error" },
    { S, "1 / 0 = 5", "Error" },          { S, "1 / 0 = c 5", "5." },
    { S, "200 + 10 % =", "220." },        { S, "50 * 10 % =", "5." },
    { S, "9 sqrt", "3." },                { S, "9 neg sqrt", "Error" },
    { S, "4 1/x", "0.25" },               { S, "0 1/x", "Error" },
    { S, "12.5 back back", "12." },       { S, "5 back", "0." },
    { S, "5 neg", "-5." },                { S, "5 neg neg", "5." },
    { S, "1.2.3", "1.23" },               { S, "8 + 5 ce 2 =", "10." },
    { S, "5 ms c 3 + mr =", "8." },       { S, "5 ms mc mr", "0." },
    // precedence and parentheses
    { I, "( 2 + 2 ) * 2 =", "8." },       { I, "2 * ( 3 + ( 4 - 1 ) ) =", "12." },
    { I, "2 + 3 x^y 2 =", "11." },        { I, "17 mod 5 =", "2." },
    { I, "( 2 + 3 ) =", "5." },           { I, "( 2 * 3 ) sqrt x^2 =", "6." },
    { I, "( 2 + 3 ) = =", "5." },         { I, "( 2 + 3 = =", "5." },
    { I, "( 2 + 3 ) * 4 = =", "80." },    { I, "( 2 + 3 ) 7 =", "7." },
    { I, "1 + ( 2 + 3 ) = =", "11." },    { I, "5 + ms * 3 =", "15." },
    { I, "5 + 1 / 0 + hex 7 =", "7" },   { S, "3 1/x * 3 - 1 =", "0." },
    { I, "( 1 + 2 ) + ( 3 + 4 ) + ( 5 * 6 ) =", "40." },  { I, "10 + 0 / 7 =", "10." },
    { I, "10 * ( 1 + 1 ) * ( 2 + 1 ) =", "60." },   { I, "2 ms c 10 + mr * 3 =", "16." },
    { I, "10 + pi - pi =", "10." },       { I, "1 + 2 ) * 3 =", "7." },
    { I, "2 * ( 3 + 4 =", "14." },        { I, "1 - 2 * - 3 =", "-4." },
    { I, "hex 6 or 3 xor 2 =", "5" },     { I, "1 + 2 lsh 3 =", "17." },
    // "(" after an operator begins with 0, as in the calculator of Windows, not with the number before the operator
    { I, "2 - (", "0." },                 { I, "2 - ( - 3 ) =", "5." },         { I, "2 * ( - 3 ) =", "-6." },
    { I, "7 * ( + 3 ) =", "21." },        { I, "7 + ( * 3 ) =", "7." },         { I, "7 * ( / 3 ) =", "0." },
    { I, "2 x^y ( - 1 ) =", "0.5" },      { I, "( - 3 ) x^y 2 =", "9." },       { I, "2 - ( - 3 x^y 2 ) =", "11." },
    { I, "2 - ( ( - 3 ) ) =", "5." },     { I, "2 - ( - ( - 3 ) ) =", "-1." },  { I, "- ( 2 + 3 ) =", "-5." },
    { I, "2 - ( - 3 =", "5." },           { I, "2 - ( - ( - 3 =", "-1." },      { I, "2 - ( + - 3 ) =", "5." },
    { I, "2 - ( - + 3 ) =", "-1." },      { I, "2 * ( - 3 ) x^2 =", "18." },    { I, "2 - ( 3 neg ) =", "5." },
    { I, "7 * ( ) =", "0." },             { I, "7 * ( =", "0." },               { I, "7 / ( ) =", "Error" },
    { I, "7 + ( cos ) =", "8." },         { I, "7 + ( neg ) =", "7." },         { I, "7 * ( ms ) c mr", "0." },
    { I, "2 - ( rad inv inv - 3 ) =", "5." },   { I, "2 - ( back - 3 ) =", "5." },    { I, "2 - ( ce - 3 ) =", "5." },
    { I, "4 ms 2 - ( mr - 3 ) =", "1." }, { I, "2 - ms ( - 3 ) =", "5." },      { I, "2 * ( - 3 ) = =", "18." },
    { I, "200 + ( 10 % ) =", "200." },    { I, "200 + ( 50 + 10 % ) =", "255." },   { I, "1 + 2 ) ) * 3 =", "7." },
    { I, "hex 2 - ( - 3 ) =", "5" },      { I, "hex byte 2 * ( - 1 ) =", "FE" }, { I, "2 - ( hex - 3 ) =", "5" },
    // "(" after a number multiplies
    { I, "( 2 ) ( 3 ) =", "6." },         { I, "2 ( 3 ) =", "6." },             { I, "2 + 5 ( 3 ) =", "17." },
    { I, "5 ( - 3 ) =", "-15." },         { I, "2 - ( 3 ) ( - 1 ) =", "5." },   { I, "2 ( 3 ( 4 ) ) ( 5 ) =", "120." },
    { I, "9 inv x^2 ( 2 ) =", "6." },     { I, "pi ( 0 ) =", "0." },            { I, "7 ms c 2 + mr ( 3 ) =", "23." },
    { I, "1 / 2 ( 3 ) =", "1.5" },        { I, "2 x^y 3 ( 2 ) =", "16." },      { I, "1.5 ( 2 =", "3." },
    { I, "2 ms ( 3 ) =", "6." },          { I, "2 rad ( 3 ) =", "6." },         { I, "0 ( 5 ) =", "0." },
    { I, "2 ( 3 ) = =", "18." },          { I, "2 ( 3 ) x^2 =", "18." },        { I, "1 / 0 ( 3 ) =", "Error" },
    { I, "200 + 10 % ( 2 ) =", "240." },  { I, "hex A ( B ) =", "6E" },         { I, "2 hex ( 3 ) =", "6" },
    { I, "5 neg ( 3 ) =", "-15." },       { I, "3 ( ) =", "0." },
    // but not after "=" or when the number was deleted; a number typed after ")" takes its place, as in Windows
    { I, "2 + 3 = ( - 1 ) =", "4." },     { I, "2 + 3 = ( 4 ) =", "4." },       { I, "2 + 3 = ms ( 4 ) =", "4." },
    { I, "2 + 3 ce ( 4 ) =", "6." },      { I, "2 + 3 back ( 4 ) =", "6." },    { I, "3 ce ( 4 ) =", "4." },
    { I, "3 back neg ( 4 ) =", "4." },    { I, "2 + 3 = neg ( 4 ) =", "-20." },
    { I, "( 4 ) =", "4." },               { I, "3 c ( 4 ) =", "4." },           { I, "fe 2 + 3 ce ( 4 ) =", "6.e+0" },
    { I, "2 + 3 = x^2 ( 4 ) =", "100." }, { I, "( 2 + 3 ) 7 =", "7." },
    { I, "0 = ( 5 ) =", "5." },           { I, "5 - 5 = ( 5 ) =", "5." },       { I, "5 + 0 = = ( 4 ) =", "4." },
    // a number exchanged with the memory after an operator is an operand
    { I, "7 ms 2 + inv ms * 3 =", "23." }, { I, "7 ms 2 + ( inv ms * 3 ) =", "23." },   { I, "7 ms 2 + inv ms ( - 1 ) =", "-5." },
    // percent
    { S, "75 + 63 %", "47.25" },          { S, "75 + 63 % =", "122.25" },
    { S, "200 - 10 % =", "180." },        { S, "200 * 10 %", "20." },
    { S, "200 * 10 % = =", "20." },       { S, "50 / 10 % =", "500." },
    { S, "5 %", "0." },                   { S, "5 + 3 = 50 %", "4." },
    { S, "2 + 200 * 10 % =", "22." },     { S, "5 + 3 = 10 =", "13." },
    // Back or CE has deleted everything: 0 goes on, not the number before it
    { S, "5 + 2 back =", "5." },          { S, "100 + 5 back - 7 =", "93." },
    { S, "8 = 2 back + 3 =", "3." },      { S, "8 = 2 back 1/x", "Error" },
    { S, "9 sqrt 2 . back back + 1 =", "1." },   { S, "8 = 1 2 back back ms c mr", "0." },
    { I, "( 8 ) 2 back + 1 =", "1." },    { I, "hex A + B back =", "A" },
    { I, "fe 5 + ce =", "5.e+0" },        { I, "8 fe ce + 1 =", "1.e+0" },
    // small numbers: 32 significant digits
    { S, "30 1/x", "0.033333333333333333333333333333333" },
    { S, "0.000123", "0.000123" },        { S, "0.000123 + 0 =", "0.000123" },
    { S, "1 / 3000 neg =", "-3.3333333333333333333333333333333e-4" },
    { I, "1 / 0 = (", "Error" },
    // functions
    { I, "30 sin", "0.5" },               { I, "60 cos", "0.5" },
    { I, "45 tan", "1." },                { I, "90 tan", "Error" },
    { I, "180 sin", "0." },               { I, "90 cos", "0." },
    { I, "rad pi cos", "-1." },           { I, "grad 100 sin", "1." },
    { I, "1 inv sin", "90." },            { I, "2 inv sin", "Error" },
    { I, "0 hyp cos", "1." },             { I, "0 inv hyp sin", "0." },
    { I, "1000 log", "3." },              { I, "1 ln", "0." },
    { I, "0 ln", "Error" },               { I, "1 inv ln", "2.7182818284590452353602874713527" },
    { I, "pi", "3.1415926535897932384626433832795" },     { I, "inv pi", "6.283185307179586476925286766559" },
    { I, "5 n!", "120." },                { I, "171 n!", "1.2410180702176678234248405241031e+309" },  { I, "4000 n!", "Error" },
    { I, "27 inv x^3", "3." },            { I, "2 inv x^2", "1.4142135623730950488016887242097" },
    { I, "8 inv x^y 3 =", "2." },         { I, "12.75 int", "12." },
    { I, "12.75 inv int", "0.75" },       { I, "1.5 dms", "1.3" },
    { I, "1.3 inv dms", "1.5" },          { I, "15 exp 3 =", "15000." },
    { I, "15 exp 3 neg =", "0.015" },
    // number bases
    { I, "255 hex", "FF" },               { I, "255 oct", "377" },
    { I, "10 bin", "1010" },              { I, "hex F F dec", "255." },
    { I, "hex 0 not", "FFFFFFFFFFFFFFFF" }, { I, "hex dword 0 not dword", "FFFFFFFF" },
    { I, "300 hex byte", "2C" },          { I, "hex F F and 0 F =", "F" },
    { I, "hex 5 xor 3 =", "6" },          { I, "hex 1 lsh 8 =", "100" },
    { I, "hex 100 inv lsh 4 =", "10" },   { I, "hex 5 / 0 =", "Error" },
    // statistics
    { I, "1 dat 2 dat 3 dat 6 dat ave", "3." }, { I, "1 dat 2 dat 3 dat sum", "6." },
    { I, "2 dat 4 dat 4 dat 4 dat 5 dat 5 dat 7 dat 9 dat inv s", "2." },
    // precision: what double could not do
    { S, "0.1 + 0.2 - 0.3 =", "0." },     { S, "2 sqrt * = - 2 =", "0." },
    { I, "2 inv x^2 x^2", "2." },         { I, "2 inv x^2 x^2 - 2 =", "0." },
    { S, "10000000000000000 + 1 =", "10000000000000001." },
    { S, "1 / 3 =", "0.33333333333333333333333333333333" },
    { S, "1 / 3 + 1 / 3 =", "0.66666666666666666666666666666667" },
    { S, "12345678901234567890123456789012345", "12345678901234567890123456789012." },   // 32 digits
    { I, "540 sin", "0." },               { I, "450 cos", "0." },
    { I, "270 tan", "Error" },            { I, "45 tan rad", "1." },
    { I, "0.5 n!", "0.88622692545275801364908374167057" },
    { I, "1 exp 50 =", "1.e+50" },        { I, "1 exp 9999 * 10 = = = = = = = = = = = =", "Error" },
    { I, "27 neg inv x^3", "-3." },       { I, "8 neg inv x^y 3 =", "-2." },
    { I, "1.5 fe", "1.5e+0" },            { I, "2 x^y 100 =", "1267650600228229401496703205376." },
    { I, "9 inv x^2 back", "3." },        { I, "2 inv x^2 deg x^2", "2." },
    // integers: 64 bits, wrapping around
    { I, "hex 7 F F F F F F F F F F F F F F F + 1 =", "8000000000000000" },
    { I, "hex 0 not dec", "18446744073709551615." },  { I, "1 neg hex dec", "18446744073709551615." },
    { I, "hex 0 not ms dec mr", "18446744073709551615." },  { I, "1 neg hex dec hex", "FFFFFFFFFFFFFFFF" },
    { I, "hex 0 not dword dec", "4294967295." },  { I, "hex 0 not + dec 1 =", "18446744073709551616." },
    { I, "oct 0 not dec", "18446744073709551615." },  { I, "bin 0 not dec", "18446744073709551615." },
    { I, "hex F F neg", "FFFFFFFFFFFFFF01" },
    { I, "hex 1 0 inv x^2", "4" },        { I, "18446744073709551616 hex", "0" },
    { I, "hex 1 B x^y 2 =", "2D9" },      { I, "5.7 and 3 =", "1." },
    // ReactOS Calc bugs fixed in the port
    { I, "360 sin", "0." },               { I, "10 inv log", "10000000000." },
    { I, "0 inv log", "1." },             { S, "5 m+ 5 m+ mr", "10." },
    { I, "5 ms hex mr", "5" },            { I, "hex F ms dec mr", "15." },
    { S, "5 % 3 + 4 =", "7." },           { S, "9 sqrt 5", "5." },
    { S, "2 + 9 sqrt =", "5." },          { S, "2 + 9 sqrt + 1 =", "6." },
    { I, "hex 2 x^y 3 =", "8" },      { I, "100000 hyp sin", "Error" },
};

// One line of the table: test_core "known answers" -c "10 + 0 / 7 ="
TEST_CASE("known answers")
{
    prepare();
    for (const auto &k : known)
        DYNAMIC_SECTION(k.keys) { CHECK(run(k.layout, k.keys) == k.expected); }
}

// Hex, Oct and Bin have no sign, and a result never has more digits than the chosen size allows
static const struct { const char *keys, *expected; } integers[] = {
    { "hex dword 9 not", "FFFFFFF6" },    { "hex word 9 not", "FFF6" },         { "hex byte 9 not", "F6" },
    { "hex 9 not", "FFFFFFFFFFFFFFF6" },  { "oct byte 5 not", "372" },          { "bin byte 101 not", "11111010" },
    { "hex byte 4 0 x^2", "0" },          { "hex byte 1 1 x^2", "21" },         { "hex byte 7 x^3", "57" },
    { "hex byte 1 1 x^3", "31" },         { "hex byte 6 n!", "D0" },            { "hex byte 9 neg", "F7" },
    { "hex byte 5 not dec", "250." },     { "hex dword 0 not dec", "4294967295." },
    { "hex byte 5 not + 1 =", "FB" },     { "hex byte 5 not / 2 =", "7D" },
    { "hex 1 2 3 4 ms byte mr", "34" },   { "hex 1 2 3 4 ms byte mr qword mr", "1234" },
    { "hex F F F F F F F F F F F F F F F E / 2 =", "7FFFFFFFFFFFFFFF" },
    { "hex F F F F F F F F F F F F F F F E mod 7 =", "0" },
    { "hex 8 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 mod 7 =", "1" },
    { "hex 7 / F F F F F F F F F F F F F F F E =", "0" },
    { "hex 7 mod F F F F F F F F F F F F F F F E =", "7" },
    { "hex 9 neg / 9 neg =", "1" },
    { "hex F F F F F F F F F F F F F F F E inv lsh 1 =", "7FFFFFFFFFFFFFFF" },
    { "hex 0 not inv x^2", "FFFFFFFF" },  { "hex 0 not inv x^y 2 =", "FFFFFFFF" },
    { "hex F F F F F F F F F F F F F F F F inv x^y 2 =", "FFFFFFFF" },
    { "hex 0 not dat 0 not dat ave", "FFFFFFFFFFFFFFFF" },
    { "hex 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 dat 0 not dat ave", "87FFFFFFFFFFFFFF" },
    { "hex 2 neg and 3 =", "2" },         { "hex 2 neg x^y 3 =", "FFFFFFFFFFFFFFF8" },
    { "hex 0 not dec", "18446744073709551615." },   { "1 neg hex dec", "18446744073709551615." },
    // a digit that does not fit the size is not accepted
    { "hex byte 1 F F", "1F" },           { "hex byte F F 0", "FF" },         { "hex byte F F 0 + 1 =", "0" },
    { "hex byte A 1 0", "A1" },           { "hex byte F A 0", "FA" },
    { "hex byte 1 0 0 back", "1" },       { "hex byte 0 0 F F", "FF" },       { "hex byte 1 F F + 1 F F =", "3E" },
    { "hex word F F F F 1", "FFFF" },     { "hex word 1 2 3 4 5", "1234" },   { "hex dword F F F F F F F F 1", "FFFFFFFF" },
    { "hex F F F F F F F F F F F F F F F F 1", "FFFFFFFFFFFFFFFF" },
    { "oct byte 3 7 7", "377" },          { "oct byte 4 0 0", "40" },         { "oct word 1 7 7 7 7 7", "177777" },
    { "oct word 2 0 0 0 0 0", "20000" },  { "oct dword 4 0 0 0 0 0 0 0 0 0 0", "4000000000" },
    { "oct 1 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7", "1777777777777777777777" },
    { "oct 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7 7", "777777777777777777777" },
    { "bin byte 1 1 1 1 1 1 1 1 1", "11111111" },     { "bin byte 1 0 0 0 0 0 0 0 0", "10000000" },
    { "hex F F F byte 5", "5" },          { "hex byte F F word 1 2 3 4", "1234" },
    // all bits are shifted out
    { "hex 1 lsh 3 F =", "8000000000000000" },        { "hex 1 lsh 4 0 =", "0" },
    { "hex 1 lsh 4 1 =", "0" },           { "hex 0 not lsh 4 0 =", "0" },     { "hex 5 lsh 0 not =", "0" },
    { "hex 0 not inv lsh 3 F =", "1" },   { "hex 0 not inv lsh 4 0 =", "0" }, { "hex 5 inv lsh 0 not =", "0" },
    { "hex byte 1 lsh 7 =", "80" },       { "hex byte 1 lsh 8 =", "0" },      { "hex byte F F inv lsh 8 =", "0" },
    { "hex byte 1 lsh 4 0 =", "0" },      { "hex 5 lsh 0 =", "5" },           { "1 lsh 64 =", "18446744073709551616." },
    { "0 not", "-1." },                   { "5 neg and 3 =", "3." },            // Dec has a sign
    { "7 neg / 2 =", "-3.5" },            { "7 neg mod 4 =", "-3." },
};

TEST_CASE("integers")
{
    for (const auto &k : integers) DYNAMIC_SECTION(k.keys) CHECK(run(I, k.keys) == k.expected);
}

// All sequences of four keys: the number that goes on, here into the memory, is the one on the display
TEST_CASE("the number on the display is the one that goes on")
{
    static const std::string keys[] = { "0", "2", ".", "+", "(", ")", "=", "neg", "sqrt", "back", "ce", "mr", "exp", "fe" };
    const size_t n = sizeof(keys) / sizeof(keys[0]);
    int checked = 0, wrong = 0;
    for (const std::string base : { "dec ", "hex " }) for (size_t i = 0; i < n * n * n * n; i++) {
        const std::string typed = base + keys[i / n / n / n] + " " + keys[i / n / n % n] + " " + keys[i / n % n] + " " + keys[i % n];
        const std::string shown = run(I, typed);
        if (shown == "Error") continue;
        press("ms c mr");
        double a, b;                                                // 2.0 and 2., 2.e+2 and 200.
        const bool same = shown == core_display() || (base == "dec " && toDouble(shown, &a) && toDouble(core_display(), &b) && a == b);
        checked++;
        if (!same && wrong++ < 10) FAIL_CHECK(typed << ": " << shown << " on the display, goes on with " << core_display());
    }
    CHECK(wrong == 0);
    CHECK(checked > 50000);
}

// C and CE, which then do the same, bring the calculator back. So does everything that puts a number in place of "Error":
// another number base, size or mode, a loaded number. Nothing is left of the old calculation then, and as long as the
// display says "Error", the calculator does not count
static const struct { const char *keys, *expected; } errors[] = {
    { "1 / 0 = ce", "0." },               { "1 / 0 = ce 5", "5." },             { "1 / 0 = c 5", "5." },
    { "1 / 0 = ce ce 2 + 3 =", "5." },    { "7 + 1 / 0 = ce 5 =", "5." },       { "( 7 + 1 / 0 ) ce 5 =", "5." },
    { "7 + 1 / 0 + ce 5 =", "5." },       { "0 ln ce 5 + 1 =", "6." },          { "5 + 0 ln ce 3 =", "3." },
    { "2 ms 1 / 0 = mr", "Error" },       { "1 / 0 = mr", "Error" },            { "2 ms 1 / 0 = mr mr + 1 =", "Error" },
    { "2 ms 1 / 0 = ce mr", "2." },       { "2 ms 1 / 0 = c mr", "2." },        { "2 ms 1 / 0 = ms m+ c mr", "2." },
    { "hex 5 / 0 = ce", "0" },            { "hex 5 / 0 = ce A", "A" },          { "hex 5 ms 5 / 0 = mr", "Error" },
    { "1 / 0 = 5", "Error" },             { "1 / 0 = + 5 =", "Error" },         { "1 / 0 = neg", "Error" },
    { "1 / 0 = back", "Error" },          { "1 / 0 = pi", "Error" },            { "1 / 0 = x^2", "Error" },
    { "53 n! hex", "Error" },             { "53 n! + = 5 hex =", "Error" },     // too large for 64 bits
    { "1 / 0 = hex", "0" },               { "1 / 0 = hex 7", "7" },             { "hex 5 / 0 = byte 7", "7" },
    { "1 / 0 = rad", "Error" },           { "1 / 0 = rad 5", "Error" },         { "1 / 0 = rad + 3 =", "Error" },
    { "1 / 0 = deg =", "Error" },         { "1 / 0 = grad sqrt", "Error" },     { "0 ln rad ms c mr", "0." },
    { "1 / 0 = 5 dec 7", "Error" },       { "hex 5 / 0 = hex 7", "Error" },     // the same base again changes nothing
    { "1 / 0 = rad ce 5 + 3 =", "8." },   { "1 / 0 = rad c pi cos", "-1." },    // the angle is switched all the same
    { "5 + 0 ln c 3 =", "3." },           { "5 + 0 ln hex 3 =", "3" },          { "5 + 0 ln hex dec 3 =", "3." },
    { "hex 5 + F F n! byte 3 =", "3" },   { "5 + ( 0 ln hex 3 ) =", "3" },
};

TEST_CASE("after an error")
{
    for (const auto &k : errors) DYNAMIC_SECTION(k.keys) CHECK(run(I, k.keys) == k.expected);
}

TEST_CASE("after an error: paste, mode, statistics, history")
{
    run(I, "1 / 0 =");
    core_paste("2+3=");                         // pasting begins with CE
    CHECK(std::string(core_display()) == "5.");

    run(I, "5 + 0 ln");
    core_set_layout(S);
    press("3 =");
    CHECK(std::string(core_display()) == "3.");
    run(I, "");
    core_stat_open(1);
    press("7 dat 5 + 0 ln");
    CHECK(std::string(core_display()) == "Error");
    core_stat_load(0);
    press("=");
    CHECK(std::string(core_display()) == "7.");
    for (const char *keys : { "( ( 1 / 0 +", "( ( 0 ln", "( ( 1 / 0 )" }) {
        run(I, keys);
        CHECK(std::string(core_paren()) == "");
    }
    run(I, "1 / 0 = rad + 3 =");
    CHECK(core_history_count() == 0);           // there was an entry "Error + 3 = 3"
}

// The newest entry of the history, "expression = result"; test_logic calculates random ones again
static const struct { int layout; const char *keys, *expected; int count; } entries[] = {
    { S, "2 + 3 * 4 =", "2 + 3 * 4 = 14", 1 },              { I, "( 2 + 3 ) * 4 =", "(2 + 3) * 4 = 20", 1 },
    { S, "5 + 3 = =", "8 + 3 = 11", 2 },                    { I, "( 2 + 3 ) = =", "(2 + 3) = 5", 1 },
    { S, "200 + 10 % =", "200 + 10% = 220", 1 },            { S, "200 * 10 % =", "200 * 10% = 20", 1 },
    { S, "55 - 19 % = =", "44.55 - 10.45 = 34.1", 2 },      { S, "5 + * 3 =", "5 * 3 = 15", 1 },
    { I, "30 sin =", "sin(30) = 0.5", 1 },                  { I, "rad 0 sin =", "sin rad(0) = 0", 1 },
    { I, "30 sin sin =", "sin(sin(30)) = 0.0087265354983739349648882139735844", 1 },
    { S, "2 + 9 sqrt =", "2 + sqrt(9) = 5", 1 },            { I, "7 neg x^y 2 =", "(-7) ^ 2 = 49", 1 },
    { S, "2 - 3 neg =", "2 - (-3) = 5", 1 },                { I, "30 sin neg =", "negate(sin(30)) = -0.5", 1 },
    { I, "hex F F + 1 =", "FF + 1 = 100", 1 },              { I, "10 + hex A =", "10[dec] + A = 14", 1 },
    { I, "1 + ( 2 + 3 =", "1 + (2 + 3) = 6", 1 },           { I, "2 * pi =", "2 * \xCF\x80 = 6.283185307179586476925286766559", 1 },
    { I, "5 exp 3 + 1 =", "5e+3 + 1 = 5001", 1 },           { S, "2 + 3 ce 4 =", "2 + 4 = 6", 1 },
    { I, "( 2 + 3 =", "(2 + 3) = 5", 1 },                   { I, "5 + ( 3 ) =", "5 + (3) = 8", 1 },
    { I, "( ( 2 + 3 ) ) * 4 =", "((2 + 3)) * 4 = 20", 1 },  { I, "( 5 ) =", "", 0 },
    { S, "2 + 3 + * 4 =", "(2 + 3) * 4 = 20", 1 },         { S, "2 + 3 * 4 = =", "14 + 3 * 4 = 26", 2 },
    { S, "9 sqrt ce + 1 =", "+1 = 1", 1 },               { S, "2 ms 9 sqrt mr + 1 =", "2 + 1 = 3", 1 },
    { S, "5 =", "", 0 },   { S, "1 / 0 =", "", 0 },         { S, "2 + 3", "", 0 },
    { S, "2 + 3 = c", "2 + 3 = 5", 1 },                     { S, "2 + 3 = 1 / 0 =", "2 + 3 = 5", 1 },
};

TEST_CASE("history")
{
    for (const auto &e : entries) DYNAMIC_SECTION(e.keys) {
        run(e.layout, e.keys);
        CHECK(core_history_count() == e.count);
        CHECK((core_history_count() ? std::string(core_history_expression(0)) + " = " + core_history_result(0) : "") == e.expected);
    }
}

// The expression line: what has been typed of the current calculation, including the number on the display.
// test_logic checks with random keys that "=" calculates just that
static const struct { const char *keys, *expected; } lines[] = {
    // a number
    { "", "" },                           { "0", "" },                          { "0 .", "0" },
    { "0 . 5", "0.5" },                   { "5", "5" },                         { "5 .", "5" },
    { "5 neg", "-5" },                    { "5 3 back", "5" },                  { "5 back", "" },
    { "5 exp 3", "5e+3" },                { "5 ce", "" },                       { "5 c", "" },
    { "mr", "" },                         { "7 ms c mr", "7" },                 { "pi", "\xCF\x80" },
    { "fe", "" },                         { "fe fe", "" },                      { "fe 5", "5" },
    { "fe 5 + 3 =", "5 + 3 =" },          { "5 + 3 = fe ce", "" },              { "8 = 2 back", "" },
    // operators; until the next number is typed the display shows the old one, the line does not
    { "2 +", "2 +" },                     { "2 + 3", "2 + 3" },                 { "2 + 3 neg", "2 + (-3)" },
    { "7 neg +", "-7 +" },                { "7 neg x^y", "(-7) ^" },            { "7 neg x^y 2", "(-7) ^ 2" },
    { "2 + *", "2 *" },                   { "2 + * - 3", "2 - 3" },             { "2 + 3 *", "2 + 3 *" },
    { "2 + 3 +", "2 + 3 +" },             { "2 * 3 + 4 * 5", "2 * 3 + 4 * 5" }, { "2 + 3 + *", "(2 + 3) *" },   // 5 is on the display
    { "2 + neg", "2 + (-2)" },            { "2 + mr", "2 + 0" },                { "7 ms + mr", "7 + 7" },
    { "2 + 3 ce", "2 + 0" },              { "2 + 3 ce *", "2 + 0 *" },          { "2 + 3 back", "2 + 0" },      // 0 is a number, too
    { "2 + 3 ce 4", "2 + 4" },            { "2 + 3 c", "" },                    { "2 + c", "" },
    { "6 or 3", "6 Or 3" },               { "6 xor 3", "6 Xor 3" },             { "6 and 3", "6 And 3" },
    { "6 lsh 3", "6 Lsh 3" },             { "6 inv lsh 3", "6 Rsh 3" },         { "6 mod 3", "6 Mod 3" },
    { "6 / 3", "6 / 3" },                 { "8 x^y 3", "8 ^ 3" },               { "8 inv x^y 3", "8 yroot 3" },
    // parentheses, as they were typed
    { "(", "(" },                         { "( (", "((" },                      { "( 2 +", "(2 +" },
    { "( 2 + 3", "(2 + 3" },              { "( 2 + 3 )", "(2 + 3)" },           { "( ( 2 + 3 ) )", "((2 + 3))" },
    { "( 3 )", "(3)" },                   { "( 3 neg )", "(-3)" },              { "( 3 ) *", "(3) *" },
    { "5 + (", "5 + (" },                 { "5 + ( 3", "5 + (3" },              { "5 + ( 3 neg )", "5 + (-3)" },
    { "( ( 2 + 3 ) + 4 ) * 2", "((2 + 3) + 4) * 2" },                           { "2 * ( 3 + 4 ) -", "2 * (3 + 4) -" },
    // the 0 before a sign is shown if it was typed
    { "2 - ( - 3 ) =", "2 - (-3) =" },    { "2 - ( -", "2 - (-" },              { "2 - ( - 3 + 4", "2 - (-3 + 4" },
    { "2 - ( - ( - 3 ) )", "2 - (-(-3))" },   { "2 - ( + 3 )", "2 - (+3)" },    { "2 - ( + - 3 )", "2 - (-3)" },
    { "2 - ( - 3 neg )", "2 - (-(-3))" }, { "( - 3 ) x^y 2", "(-3) ^ 2" },      { "- 3 x^y 2", "-3 ^ 2" },
    { "- 3", "-3" },                      { "- 3 =", "-3 =" },                  { "- 3 = =", "-3 - 3 =" },
    { "- 3 + 5 * 2", "-3 + 5 * 2" },      { "- 3 + *", "(-3) *" },              { "- 9 sqrt", "-sqrt(9)" },
    { "5 c - 3", "-3" },                  { "5 ce - 3", "-3" },                 { "5 / 0 = c - 3", "-3" },
    { "0 - 3", "0 - 3" },                 { "2 - ( 0 - 3 )", "2 - (0 - 3)" },   { "5 - 5 = - 3", "0 - 3" },
    { "7 * ( * 3", "7 * (0 * 3" },        { "7 * ( - * 3", "7 * (0 * 3" },      { "7 * ( sqrt", "7 * (sqrt(0)" },
    { "7 * ( )", "7 * (0)" },             { "7 * ( - )", "7 * (-0)" },          { "7 / ( ) =", "7 / (0) =" },
    { "5 ( - 3", "5 * (-3" },              { "2 - ( rad - 3", "2 - (-3" },       { "2 - ( back - 3", "2 - (-3" },
    { "- 10 hex", "-A" },            { "2 - ( hex - 3", "2[dec] - (-3" },  { "2 - ( - hex 3", "2[dec] - (-3" },
    { "- 3 + hex 5", "(-3)[dec] + 5" },   { "200 + ( - 10 % )", "200 + (-10%)" },   { "5 / 0 = hex - 3", "-3" },
    { "7 ms c inv ms", "7" },             { "7 ms 2 + inv ms", "2 + 7" },       { "7 ms 2 + ( inv ms", "2 + (7" },
    { "5 (", "5 * (" },                   { "2 + 5 (", "2 + 5 * (" },               { "( 2 + 3 ) 7", "7" },         // the number before 7
    { "1 + ( 2 + 3 ) 7", "1 + 7" },       { ")", "" },                          { "5 )", "5" },                 // is not used
    { "( 2 ) ( 3 ) =", "(2) * (3) =" },   { "9 sqrt ( 3", "sqrt(9) * (3" },     { "2 + 3 ce (", "2 + (" },
    { "2 + 3 = ( 4", "(4" },              { "1 / 0 ( 3", "1 / 0 *" },           { "( 1 / 0 ) (", "(1 / 0)" },
    // functions
    { "9 sqrt", "sqrt(9)" },              { "2 + 9 sqrt", "2 + sqrt(9)" },      { "( 2 + 3 ) x^2", "sqr(2 + 3)" },
    { "( 3 ) sin", "sin(3)" },            { "rad 1 cos", "cos rad(1)" },        { "30 sin neg", "negate(sin(30))" },
    { "9 sqrt 5", "5" },                  { "2 + 9 sqrt 5", "2 + 5" },          { "2 + sqrt", "2 + sqrt(2)" },
    { "9 sqrt fe", "sqrt(9)" },           { "9 sqrt ms", "sqrt(9)" },           { "7 ms 9 sqrt inv ms", "7" },
    // percent
    { "200 + 10 %", "200 + 10%" },        { "200 * 10 %", "200 * 10%" },        { "5 + 200 * 10 %", "5 + 200 * 10%" },
    { "200 + 10 % -", "200 + 10% -" },    { "200 + ( 5 + 5 ) %", "200 + (5 + 5)%" }, { "200 + 5 = 10 %", "20.5" },
    // the result: the calculation stays above it until another one begins
    { "2 + 3 =", "2 + 3 =" },             { "2 + 3 = =", "5 + 3 =" },           { "2 + =", "2 + 2 =" },
    { "( ( 2 + 3 ) + 4 ) * 2 =", "((2 + 3) + 4) * 2 =" },                       { "2 * ( 3 + 4 =", "2 * (3 + 4) =" },
    { "( 2 + 3 =", "(2 + 3) =" },         { "( ( 2 + 3 =", "((2 + 3)) =" },     { "5 + ( =", "5 + (0) =" },
    { "55 - 19 % = =", "44.55 - 10.45 =" }, { "9 sqrt =", "sqrt(9) =" },        { "1 / 3 = + 1", "0.33333333333333333333333333333333 + 1" },
    { "5 =", "5 =" },                     { "( 5 ) =", "(5) =" },               { "=", "" },
    { "2 + 3 = +", "5 +" },               { "2 + 3 = 7", "7" },                 { "2 + 3 = 7 =", "7 + 3 =" },
    { "2 + 3 = sqrt", "sqrt(5)" },        { "2 + 3 = neg", "-5" },              { "2 + 3 = (", "(" },
    { "2 + 3 = ce", "" },                 { "2 + 3 = c", "" },                  { "2 + 3 = 0", "" },
    { "2 + 3 = ms", "2 + 3 =" },          { "2 + 3 = m+", "2 + 3 =" },          { "2 + 3 = mc", "2 + 3 =" },
    { "2 + 3 = fe", "2 + 3 =" },          { "2 + 3 = rad inv", "2 + 3 =" },     { "2 + 3 = back", "2 + 3 =" },
    { "7 ms 2 + 3 = inv ms", "7" },       { "2 + 3 = hex", "5" },               { "5 - 5 = hex", "" },
    // other number bases
    { "hex F F + 1 =", "FF + 1 =" },      { "10 + hex", "10[dec] +" },          { "10 + 15 hex", "10[dec] + F" },
    { "10 + hex A =", "10[dec] + A =" },  { "hex 1 2 3 4 byte", "34" },         { "hex F + byte", "F +" },
    { "hex 1 2 3 3 + 1 = byte", "34" },   { "hex F + 1 = byte", "F + 1 =" },
    // an error: what it came from, until something else is on the display
    { "1 / 0 =", "1 / 0 =" },             { "0 / =", "0 / 0 =" },               { "1 / 0 +", "1 / 0 +" },
    { "2 + 5 / 0 -", "2 + 5 / 0 -" },     { "5 / 0 x^y +", "5 / 0 +" },         { "1 / 0 %", "1 / 0%" },
    { "2 * ( 1 / 0 )", "2 * (1 / 0)" },   { "2 * ( 1 / 0 =", "2 * (1 / 0) =" }, { "1 / ( 2 - 2 =", "1 / (2 - 2) =" },
    { "( 1 / ( 0 ) )", "(1 / (0))" },     { "7 dat 2 * s", "2 *" },             { "7 dat 2 * 5 s", "2 * 5" }, // s needs two numbers
    { "7 dat c s", "" },                  { "7 dat c fe s", "" },
    { "0 ln", "ln(0)" },                  { "5 + 0 ln", "5 + ln(0)" },          { "2 + 3 = - 5 = ln", "ln(0)" },
    { "10 x^y 99 = = =", "1e+9801 ^ 99 =" },                                    { "1 / 0 = 5", "1 / 0 =" },
    { "1 / 0 = rad", "1 / 0 =" },         { "1 / 0 = (", "1 / 0 =" },           { "1 / 0 = sqrt", "1 / 0 =" },
    { "1 / 0 = ce", "" },                 { "1 / 0 = c 5", "5" },               { "5 + 0 ln ce 3", "3" },
    { "1 / 0 = hex", "" },                { "1 / 0 = hex 7", "7" },             { "hex 5 / 0 = byte", "" },
    { "53 n! hex", "fact(53)" },          { "2 + 53 n! hex", "2 + fact(53)" },  // too large for 64 bits
};

static std::string line() { return core_expression(); }

TEST_CASE("expression line")
{
    for (const auto &l : lines) DYNAMIC_SECTION(l.keys) { run(I, l.keys); CHECK(line() == l.expected); }
}

TEST_CASE("expression line: other ways to change the number")
{
    run(I, "");
    core_paste("(2+3)*4");
    CHECK(line() == "(2 + 3) * 4");
    for (const char *text : { "2-(-3)", "-3+5", "-(2+3)*(-4)", "(-3)", "(+3)" }) {
        press("c");
        core_paste(text);
        std::string got = line();
        got.erase(std::remove(got.begin(), got.end(), ' '), got.end());
        CHECK(got == text);
    }
    press("c");
    core_paste("2(3+4)(5)");
    CHECK(line() == "2 * (3 + 4) * (5)");
    press("c");
    core_paste("(2+3)*4");
    core_paste("=");                                        // pasting begins with CE
    CHECK(line() == "(2 + 3) * 0 =");

    run(I, "7 * 6 = 5 +");
    core_history_load(0);
    CHECK(line() == "5 + 42");
    press("=");
    CHECK(line() == "5 + 42 =");
    core_history_load(0);
    CHECK(line() == "47");
    press("1 / 0 =");
    core_history_load(0);
    CHECK(line() == "47");

    run(I, "");
    core_stat_open(1);
    press("7 dat");
    CHECK(line() == "7");
    press("2 +");
    core_stat_load(0);
    CHECK(line() == "2 + 7");
    press("c 2 - (");                                       // in parentheses, too
    core_stat_load(0);
    press("- 3 ) =");
    CHECK(line() == "2 - (7 - 3) =");
    press("c 2 +");
    core_stat_load(0);
    press("* 3");                                           // it is a number: "*" does not replace the "+"
    CHECK(line() == "2 + 7 * 3");
    press("=");
    CHECK(std::string(core_display()) == "23.");
    press("ave");
    CHECK(line() == "7");
    press("1 + 1 = 3 +");
    core_history_load(0);
    press("* 5 =");
    CHECK(line() == "3 + 2 * 5 =");

    run(LAYOUT_CONVERSION, "2 +");
    core_convert(4, 0, 1);                                  // any two units
    CHECK(line() == "2 + " + std::string(core_display()));
    press("=");
    core_convert(4, 0, 1);
    CHECK(line() == core_display());
    press("2 + 9 exp 9 9 9 9");
    core_convert(0, 0, 1);                                  // degrees to minutes: too large
    CHECK(std::string(core_display()) == "Error");
    CHECK(line() == "2 + 9e+9999");

    run(I, "( 5 + 3");                                      // another mode puts 0 in place of the number, no more
    core_set_layout(S);
    CHECK(line() == "(5 + 0");
    core_set_layout(I);
    press("( 2 ) =");
    CHECK(line() == "(5 + (2)) =");
    core_set_layout(I);
    CHECK(line() == "");
    press("0 ln");
    core_set_layout(S);
    CHECK(line() == "");
    press("5");
    core_set_layout(I);
    press("- 3");
    CHECK(line() == "-3");

    run(I, "1 2 3 4 + 5 6 7 8");
    core_set_grouping(1);
    CHECK(line() == "1234 + 5,678");
    for (const char *before : { "= 1 / 0 =", "1 + 2 =", "1 + 2" }) {
        press(before);
        core_reset();
        CHECK(line() == "");
    }
}

TEST_CASE("many parentheses")
{
    std::string open, close;
    for (int i = 0; i < 200; i++) { open += "- ( "; close += ") "; }
    CHECK(run(I, open + "3 " + close + "=") == "3.");           // an even number of signs
    CHECK(run(I, open + "- 3 =") == "-3.");                     // "=" closes them
    CHECK(run(I, open) == "0.");
    CHECK(std::string(core_paren()) == "(=200");
    core_set_layout(S);                                         // where there are no buttons for them
    press("5 =");
    CHECK(std::string(core_display()) == "5.");
    CHECK(std::string(core_paren()) == "");
}

TEST_CASE("history: back to the display")
{
    run(I, "1 / 3 = 2 + 3 = hex F 0 + F =");
    REQUIRE(core_history_count() == 3);
    CHECK(core_history_base(0) == IDC_RADIO_HEX);
    CHECK(core_history_base(1) == IDC_RADIO_DEC);
    core_history_load(1);                                   // the newest is 0
    CHECK(std::string(core_display()) == "5");
    core_press(keyId("dec"));
    core_history_load(0);
    CHECK(std::string(core_display()) == "255.");           // FF
    core_history_load(2);                                   // with all digits, not only those shown
    for (const std::string &k : splitKeys("* 3 - 1 =")) core_press(keyId(k));
    CHECK(std::string(core_display()) == "0.");
    for (int n : { 99, 4, -1 }) {                           // there are none
        core_press(keyId("8"));
        core_history_load(n);
        CHECK(std::string(core_display()) == "8.");
        core_press(keyId("c"));
    }

    for (const std::string &k : splitKeys("c 10 +")) core_press(keyId(k));
    core_history_load(2 + 1);                               // as the second operand; 1 / 3
    core_press(keyId("="));
    CHECK(std::string(core_display()) == "10.333333333333333333333333333333");
    for (const std::string &k : splitKeys("5 + 1 / 0 =")) core_press(keyId(k));
    CHECK(std::string(core_display()) == "Error");
    core_history_load(0);                                   // brings back from an error, nothing is left of "5 +"
    core_press(keyId("="));
    CHECK(std::string(core_display()) == "10.333333333333333333333333333333");

    for (int i = 0; i < 150; i++) for (const std::string &k : splitKeys("1 + 1 =")) core_press(keyId(k));
    CHECK(core_history_count() == 100);
    core_history_clear();
    CHECK(core_history_count() == 0);
}

// Pasted characters go the same way as the keys
TEST_CASE("pasting digits that do not fit")
{
    run(I, "hex byte");
    core_paste("1FF");
    CHECK(std::string(core_display()) == "1F");
    run(I, "bin");
    core_paste("1021");
    CHECK(std::string(core_display()) == "101");
    run(I, "oct");
    core_paste("189");
    CHECK(std::string(core_display()) == "1");
}

TEST_CASE("statistics in a smaller size")
{
    run(I, "hex 1 2 3 4 dat byte");
    core_stat_load(0);
    CHECK(std::string(core_display()) == "34");
}

TEST_CASE("functions match libm on a grid of values")
{
    static const struct { const char *keys; double (*f)(double); double from, to; } list[] = {
        { "sin", std::sin, 0, 6 }, { "cos", std::cos, 0, 6 }, { "inv tan", std::atan, 0, 9 }, { "inv x^2", std::sqrt, 0, 900 },
        { "ln", std::log, 0.1, 90 }, { "log", std::log10, 0.1, 90 }, { "hyp sin", std::sinh, 0, 9 }, { "inv hyp sin", std::asinh, 0, 9 } };
    prepare();
    for (const auto &l : list)
        for (int n = 0; n <= 50; n++) {
            char x[32];
            std::snprintf(x, sizeof(x), "%.4f", l.from + (l.to - l.from) * n / 50);
            CAPTURE(x, l.keys);
            double got = 0;
            REQUIRE(toDouble(run(I, std::string("rad ") + x + " " + l.keys), &got));
            const double want = l.f(std::strtod(x, nullptr));
            REQUIRE(std::fabs(got - want) <= 1e-11 * std::fmax(1.0, std::fabs(want)));
        }
}

TEST_CASE("digit grouping and copying")
{
    prepare();
    core_set_locale(",", "\xC2\xA0");                       // Russian locale: no-break space
    core_set_grouping(1);
    for (const std::string &k : splitKeys("1234567.891 neg")) core_press(keyId(k));
    char copy[1100];
    core_copy_text(copy, sizeof(copy));
    CHECK(std::string(core_display()) == "-1\xC2\xA0" "234\xC2\xA0" "567,891");
    CHECK(std::string(copy) == core_display());
}

// A GUI toolkit enables the system locale, where printf/scanf may expect a decimal comma
TEST_CASE("the system locale does not break parsing")
{
    prepare();
    if (!std::setlocale(LC_ALL, "ru_RU.UTF-8") && !std::setlocale(LC_ALL, "de_DE.UTF-8")) SKIP("no locale with a decimal comma");
    const std::string got = run(S, "1.5 + 2.25 =");
    std::setlocale(LC_ALL, "C");
    CHECK(got == "3.75");
}

TEST_CASE("pasting")
{
    prepare();
    core_paste("(2+3)*4,5=");
    CHECK(std::string(core_display()) == "22.5");
    core_reset();
    core_paste("12 abc 34");
    CHECK(std::strlen(core_display()) > 0);
}

// Nothing may crash or hang (most useful with -DSANITIZE=ON)
TEST_CASE("100,000 random key presses")
{
    std::uint32_t seed = 12345;
    auto rnd = [&seed](int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % std::uint32_t(n)); };
    prepare();
    for (int i = 0; i < 100000; i++) {
        const int r = rnd(400);
        if (r == 0) core_set_layout(rnd(3));
        else if (r == 1) core_set_grouping(rnd(2));
        else if (r == 2) core_stat_open(rnd(2));
        else if (r == 3) {
            const int category = rnd(int(conv_table_len)), from = rnd(4), to = rnd(4);
            core_convert(category, from, to);
        }
        else if (r < 200) core_press(IDC_BUTTON_7 + rnd(14));
        else core_press(IDC_RADIO_HEX + rnd(IDC_BUTTON_XrY - IDC_RADIO_HEX + 1));
        if (!*core_display()) FAIL("empty display after press " << i);
    }
}
