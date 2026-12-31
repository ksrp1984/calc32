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
#include <random>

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
    { I, "5 ms c 3 inv m+ mr", "2." },    { I, "5 ms 3 inv ms", "5." },         { I, "5 ms 3 inv ms mr", "3." },
    { I, "3 inv ms", "0." },              { I, "3 inv ms mr", "3." },           { I, "5 ms 5 inv m+ mr", "0." },
    // the memory keeps the number whatever the base and the size are
    { I, "1.5 ms hex mr", "1" },          { I, "1.5 ms hex mr dec mr", "1.5" }, { I, "1 neg ms hex mr dec mr", "-1." },
    { I, "300 ms hex byte mr dec mr", "300." }, { I, "1.5 ms hex 1 m+ mr", "2" },   { I, "1.5 ms hex 1 m+ dec mr", "2.5" }, { I, "hex F F ms dec 0.5 m+ hex 1 m+ dec mr", "256.5" },
    { I, "8 exp 3 inv 2", "2." },           { I, "1.50 hyp", "1.5" },           { I, "2 + 12 inv x^y 3 =", "4.2894284851066637356160844238794" },
    { I, "hex F F ms dec 0.5 m+ mr", "255.5" }, { I, "5 ms hex byte F F m+ mr", "4" }, { I, "hex byte F 0 ms word F F m+ mr", "1EF" },
    { I, "1.5 ms hex 7 inv ms", "1" },    { I, "1.5 ms hex 7 inv ms dec mr", "7." },   { I, "1.5 ms hex mr * 2 =", "2" },
    // precedence and parentheses
    { I, "( 2 + 2 ) * 2 =", "8." },       { I, "2 * ( 3 + ( 4 - 1 ) ) =", "12." },
    { I, "2 + 3 x^y 2 =", "11." },        { I, "17 mod 5 =", "2." },
    { I, "( 6 or 1 ) * 2 =", "14." },     { I, "2 * ( 6 xor 1 + 1 ) =", "8." },
    { I, "( 2 + 3 ) =", "5." },           { I, "( 2 * 3 ) sqrt x^2 =", "6." },
    { I, "( 2 + 3 ) = =", "5." },         { I, "( 2 + 3 = =", "5." },
    { I, "( 2 + 3 ) * 4 = =", "80." },    { I, "( 2 + 3 ) 7 =", "7." },
    { I, "( 2 + 3 inv ) * 2 =", "10." },  { I, "inv ( 2 + inv 3 ) inv * 2 inv =", "10." },     // Inv is for the functions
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
    { I, "2 + 3 ce rad ( 4 ) =", "6." },  { I, "2 + 3 back mc ( 4 ) =", "6." },
    { I, "3 back neg ( 4 ) =", "4." },    { I, "2 + 3 = neg ( 4 ) =", "-20." },
    { I, "( 4 ) =", "4." },               { I, "3 c ( 4 ) =", "4." },           { I, "fe 2 + 3 ce ( 4 ) =", "6.e+0" },
    { I, "2 + 3 = x^2 ( 4 ) =", "100." }, { I, "( 2 + 3 ) 7 =", "7." },
    { I, "0 = ( 5 ) =", "5." },           { I, "5 - 5 = ( 5 ) =", "5." },       { I, "5 + 0 = = ( 4 ) =", "4." },
    // the same number in another base or size is still what "=" gave
    { I, "hex F F + 1 = dec ( 2 + 3 ) * 4 =", "20." },  { I, "2 + 3 = hex ( 4 ) =", "4" },  { I, "2 + 3 = hex dec ( 4 ) =", "4." },
    { I, "5 - 5 = hex ( 4 ) =", "4" },    { I, "hex F F F + 1 = byte ( 4 ) =", "4" },       { I, "hex F F F + 5 = byte ( 3 ) =", "3" },
    { I, "2 + 3 = ms hex ( 4 ) =", "4" }, { I, "hex F F + 1 = byte dec ( 4 ) =", "4." },    { I, "2 + 3 = hex ( - 1 ) =", "4" },
    { I, "2 + 3 = hex + 1 =", "6" },      { I, "2 + 3 = hex = =", "B" },        { I, "hex F F F + 5 = byte + 1 =", "5" },
    { I, "2 + 3 = hex 7 ( 4 ) =", "1C" }, { I, "2 + 3 = hex x^2 ( 4 ) =", "64" },   { I, "2 + 3 = hex neg ( 4 ) =", "FFFFFFFFFFFFFFEC" },
    { I, "( 2 + 3 ) hex ( 4 ) =", "14" }, { I, "2 + 3 hex ( 4 ) =", "E" },      { I, "1 / 0 = hex ( 4 ) =", "4" },
    // a number exchanged with the memory after an operator is an operand
    { I, "7 ms 2 + inv ms * 3 =", "23." }, { I, "7 ms 2 + ( inv ms * 3 ) =", "23." },   { I, "7 ms 2 + inv ms ( - 1 ) =", "-5." },
    // percent
    { S, "75 + 63 %", "47.25" },          { S, "75 + 63 % =", "122.25" },
    { S, "200 - 10 % =", "180." },        { S, "200 * 10 %", "20." },
    { S, "200 * 10 % = =", "20." },       { S, "50 / 10 % =", "500." },
    { S, "5 %", "0." },                   { S, "5 + 3 = 50 %", "4." },
    { S, "2 + 200 * 10 % =", "22." },     { S, "5 + 3 = 10 =", "13." },
    { S, "200 + 5 neg % =", "190." },     { S, "200 * 5 neg % =", "-10." },     { S, "55 + 19 neg % = =", "34.1" },
    { I, "200 + ( 5 + 5 ) % * 2 =", "240." },   { I, "200 + 5 % hex =", "D2" }, { S, "9 exp 9 9 9 9 + 9 exp 9 9 9 9 %", "Error" },
    // Back or CE has deleted everything: 0 goes on, not the number before it
    { S, "5 + 2 back =", "5." },          { S, "100 + 5 back - 7 =", "93." },
    { S, "8 = 2 back + 3 =", "3." },      { S, "8 = 2 back 1/x", "Error" },
    { S, "9 sqrt 2 . back back + 1 =", "1." },   { S, "8 = 1 2 back back ms c mr", "0." },
    { I, "( 8 ) 2 back + 1 =", "1." },    { I, "hex A + B back =", "A" },
    { I, "fe 5 + ce =", "5.e+0" },        { I, "8 fe ce + 1 =", "1.e+0" },      { I, "fe", "0.e+0" },     { I, "fe 5 back", "0." },
    { I, "8 fe ce", "0." },               { I, "8 fe ce =", "0.e+0" },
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
    { I, "2 neg x^y ( 6 / 2 ) =", "-8." }, { I, "2 neg x^y ( 1.5 * 2 ) =", "-8." },     { I, "32 neg x^y 0.2 =", "-2." },
    { I, "4 neg x^y ( 2 / 4 ) =", "Error" },    { I, "4 neg x^y 0.5 =", "Error" },      { I, "2 neg x^y 0 =", "1." },
    { I, "2 x^y 3.1415926535897932384626433832795 =", "8.824977827076287623856429604208" },
    { I, "0.5 inv sin dms", "30." },      { I, "1 inv tan dms", "45." },                { I, "20.2 inv dms sin inv sin dms", "20.2" },
    { I, "1000 log int", "3." },          { I, "1000 log hex", "3" },                   { I, "1000 log n!", "6." },
    { I, "1 inv log log inv hyp cos", "0." },
    { I, "1.2345678901234567 ln inv ln mod 0.0000000000000001 =", "0." },
    { I, "2 exp 25 neg log inv log mod 1 exp 26 neg =", "0." },
    // not whole, there is just no room for the fraction: ...960.83, ...131.9945, ...981.347
    { I, "72.8 inv ln", "41365500417623534311372160496961." },
    { I, "72.8 inv ln int", "41365500417623534311372160496960." },
    { I, "73.14 inv ln mod 1 = * 100 = int", "99." },   { I, "71.86 inv ln mod 1 = * 100 = int", "34." },
    // on the way 9.608312543869257435350886801295, which is nearly the number inside by chance
    { I, "115 * 5.057 * 2.577 / 9.289 / 4.467 / 9.595 * 9.711 * 7.991 / 6.229 / 5.757 / 2.079 "
         "/ 5.057 / 2.577 * 9.289 * 4.467 * 9.595 / 9.711 / 7.991 * 6.229 * 5.757 * 2.079 = int", "115." },
    { I, "3 - 1 exp 35 neg = int", "2." },      { I, "1 exp 40 + 7 = mod 10 =", "7." },     // exact numbers stay as they are
    { I, "12.75 inv int", "0.75" },       { I, "1.5 dms", "1.3" },
    { I, "1.3 inv dms", "1.5" },          { I, "1.23 dms", "1.1348" },      { I, "1.1348 neg inv dms", "-1.23" },     // 13 minutes 48 seconds
    { I, "12.3456789 dms", "12.204444404" },    { I, "12.204444404 inv dms", "12.3456789" },
    { I, "359.9999 neg dms", "-359.595964" },   { I, "1.0001 inv dms", "1.0002777777777777777777777777778" },
    { I, "15 exp 3 =", "15000." },        { I, "15 exp 3 neg =", "0.015" },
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
    // the largest and the smallest numbers
    { I, "1 exp 5 0 0 0 inv x^2", "1.e+2500" },         { I, "1 exp 5 0 0 0 neg inv x^2", "1.e-2500" },         { I, "1 exp 9 9 9 9 inv x^3", "1.e+3333" },
    { I, "4 exp 5 0 0 0 x^y 0.5 =", "2.e+2500" },       { I, "8 neg exp 3 0 0 0 inv x^y 3 =", "-2.e+1000" },    { I, "32 neg exp 5 0 0 inv x^y 5 =", "-2.e+100" },
    { I, "1 exp 9 9 9 9 log", "9999." },                { I, "1 exp 9 9 9 9 neg log", "-9999." },
    { I, "1 exp 9 9 9 9 ln", "23023.548344847462794495896555389" },     { I, "1 exp 9 9 9 9 neg ln", "-23023.548344847462794495896555389" },
    { I, "1 / 3 * 1 exp 9 9 9 9 =", "3.3333333333333333333333333333333e+9998" },
    { I, "2 inv x^2 * 1 exp 9 9 9 9 * 5 =", "7.0710678118654752440084436210485e+9999" },    { I, "2 inv x^2 * 1 exp 9 9 9 9 * 10 =", "Error" },
    { I, "2 inv x^2 * 1 exp 9 9 9 9 neg * 5 =", "7.0710678118654752440084436210485e-9999" },    { I, "1 exp 9 9 9 9 neg x^2", "0." },
    { I, "9.9 exp 9 9 9 9 neg / 7 * 7 =", "9.9e-9999" },
    { I, "1 exp 9 9 9 9 sin", "Error" },                { I, "1 exp 9 9 9 9 cos", "Error" },                    { I, "1 exp 9 9 9 9 tan", "Error" },    // at once
    { I, "1 exp 100 sin", "-0.98480775301220805936674302458952" },              { I, "1 exp 30 inv tan", "89.999999999999999999999999999943" },
    { I, "1 neg exp 30 inv tan", "-89.999999999999999999999999999943" },        { I, "grad 1 exp 30 inv tan", "99.999999999999999999999999999936" },
    { I, "rad 1 exp 30 inv tan", "1.5707963267948966192313216916388" },         { I, "1 exp 9 9 9 9 neg inv tan", "5.7295779513082320876798154814105e-9998" },
    { I, "30 hyp tan", "0.99999999999999999999999998248698" },                  { I, "200 hyp tan", "1." },
    { I, "1 exp 9 9 9 9 hyp tan", "1." },               { I, "1 neg exp 9 9 9 9 hyp tan", "-1." },
    { I, "1 exp 9 9 9 9 neg 1/x", "1.e+9999" },         { I, "1 exp 9 9 9 9 neg neg", "1.e+9999" },             { I, "1 exp 9 9 9 9 1/x", "1.e-9999" },
    { I, "1.5 fe", "1.5e+0" },            { I, "2 x^y 100 =", "1267650600228229401496703205376." },
    { I, "3 exp 40 1/x fe", "3.3333333333333333333333333333333e-41" },  { I, "0.05 fe", "5.e-2" },
    { I, "30 1/x fe", "3.3333333333333333333333333333333e-2" },         { I, "2 / 300 = neg fe", "-6.6666666666666666666666666666667e-3" },
    { I, "1.5 log inv int fe", "1.7609125905568124208128900853062e-1" }, { I, "0 fe", "0.e+0" },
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
    // And, Or, Xor and Not in Dec: a number has no size there, 2^63 is not a negative one
    { I, "18446744073709551615 or 0 =", "18446744073709551615." },
    { I, "18446744073709551616 or 1 =", "18446744073709551617." },
    { I, "5 xor 9223372036854775808 =", "9223372036854775813." },
    { I, "9223372036854775808 and 9223372036854775808 =", "9223372036854775808." },
    { I, "9223372036854775808 not", "-9223372036854775809." },          { I, "18446744073709551616 not not", "18446744073709551616." },
    { I, "9223372036854775808 and 1 neg =", "9223372036854775808." },
    { I, "18446744073709551616 neg or 5 =", "-18446744073709551611." },
    { I, "hex F F F F F F F F F F F F F F F F dec or 0 =", "18446744073709551615." },
    { I, "hex 8 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 or dec 1 =", "9223372036854775809." },
    { I, "18446744073709551617 or hex 2 =", "3" },                      { I, "9223372036854775809 neg and hex F =", "F" },
    { I, "5 neg and 255 =", "251." },     { I, "5 neg xor 4 =", "-1." },        { I, "5 neg or 2 =", "-5." },
    { I, "18446744073709551617 neg hex", "FFFFFFFFFFFFFFFF" },          { I, "36893488147419103233 hex", "1" },
    { I, "5 inv lsh 3 =", "0.625" },      { I, "5 lsh 3 neg =", "0.625" },      { I, "5 inv lsh 3 neg =", "40." },
    { I, "5 lsh 3.9 =", "40." },          { I, "1 lsh 50000 =", "Error" },      { I, "1 inv lsh 50000 =", "Error" },
    { I, "7019.22 xor 1 =", "7018." },    { I, "7.9 neg or 0 =", "-7." },       { I, "7.9 neg not", "6." },
    { I, "1 neg not", "0." },             { I, "1 neg not xor 5 =", "5." },     { I, "0 neg not", "-1." },
    { I, "46 n! xor 46 n! =", "0." },     { I, "46 n! mod 1000007 =", "177886." },
    { I, "46 n! or 1 = mod 1000007 =", "177887." },     { I, "46 n! neg or 1 = mod 1000007 =", "-177885." },
    { I, "53 n! or 1 =", "Error" },       { I, "53 n! not", "Error" },
    // ReactOS Calc bugs fixed in the port
    { I, "360 sin", "0." },               { I, "10 inv log", "10000000000." },
    { I, "0 inv log", "1." },             { S, "5 m+ 5 m+ mr", "10." },
    { I, "5 ms hex mr", "5" },            { I, "hex F ms dec mr", "15." },
    { S, "5 % 3 + 4 =", "7." },           { S, "9 sqrt 5", "5." },
    { S, "2 + 9 sqrt =", "5." },          { S, "2 + 9 sqrt + 1 =", "6." },
    { I, "hex 2 x^y 3 =", "8" },      { I, "100000 hyp sin", "Error" },
};

// "M" is shown as long as the memory is not 0, as in XP
TEST_CASE("the sign of the memory")
{
    static const struct { const char *keys, *sign; } table[] = {
        { "", "" },             { "5 ms", "M" },              { "5 m+", "M" },         { "0 ms", "" },           { "0 m+", "" },
        { "5 ms mc", "" },      { "5 ms c", "M" },            { "5 ms ce 1 / 0 =", "M" },  { "5 ms 0 ms", "" },  { "5 ms 5 neg m+", "" },
        { "5 ms 5 inv m+", "" },    { "5 ms 6 inv m+", "M" }, { "5 ms 0 inv ms", "" }, { "3 inv ms", "M" },      { "5 ms hex dec", "M" },
        { "0.5 ms hex", "M" },  { "hex byte F F ms 1 m+", "" } };
    for (const auto &t : table) DYNAMIC_SECTION(t.keys) { run(I, t.keys); CHECK(std::string(core_memory()) == t.sign); }
}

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
    { "hex 0 not x^2", "1" },             { "hex 0 not x^3", "FFFFFFFFFFFFFFFF" },  { "hex 1 2 3 4 5 6 7 8 9 A B C x^2", "33F68D27BDC6BA10" },
    { "hex 0 n!", "1" },                  { "hex 1 4 n!", "21C3677C82B40000" }, { "hex 1 5 n!", "C5077D36B8C40000" },     // 21! is more than 64 bits
    { "hex 2 8 n!", "FF05254000000000" }, { "hex 4 1 n!", "8000000000000000" }, { "hex 4 2 n!", "0" },  { "hex 0 not n!", "0" },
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
    // a smaller size after an operator, then another operator: the first number is whole, the display has the chosen size
    { "hex F F F F F + byte -", "FF" },   { "hex F F F F F + byte - 1 =", "FE" },     { "hex F F F F F + byte +", "FF" },
    { "hex F F F F F + byte - dec", "255." },         { "hex F F F F F + byte - qword", "FF" },
    { "hex F F F F F / byte =", "10" },   { "hex F F F F F + byte / =", "10" },       { "hex F F F F F + word / byte lsh", "FF" },
    { "oct 1 7 7 7 7 7 7 + byte *", "377" },          { "1048575 + bin byte -", "11111111" },
    { "32 n! + hex /", "AC18B9A580000000" },          { "32 n! + hex byte lsh", "0" },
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
    static const std::string both[2][15] = {
        { "0", "2", ".", "+", "(", ")", "=", "neg", "sqrt", "back", "ce", "mr", "exp", "fe", "@1" },
        { "0", "2", "A 1 2", "+", "(", ")", "=", "neg", "not", "back", "ce", "mr", "byte", "qword", "@1" } };
    const size_t n = 15;
    int checked = 0, wrong = 0;
    for (const std::string base : { "dec ", "hex " }) for (size_t i = 0; i < n * n * n * n; i++) {
        const auto &keys = both[base == "hex "];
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

// log 1000 is 2.9999999999999999999999999999999999999 inside, and the display shows 3. A result that is shown in full is the
// number shown: every function of it gives the same as for 3 that was typed
TEST_CASE("functions of a result are those of the number on the display")
{
    static const std::string results[] = {
        "sqrt x^2", "inv x^3 x^3", "ln inv ln", "inv ln ln", "log inv log", "inv log log", "sin * 2 =", "inv tan tan", "x^y 0.5 = x^2",
        "x^2 x^y 0.5 =", "/ 200 = inv sin sin * 200 =", "rad sin inv sin", "inv hyp sin hyp sin", "/ 20 = inv sin", "/ 20 = inv cos",
        "1/x 1/x", "/ 7 * 7 =", "/ 200 * 200 =", "sqrt x^2 / 8 =", "inv log log / 10 =", "sqrt x^2 neg", "sqrt x^2 1/x",
        "sqrt x^2 * 45 =", "exp 40 log inv log", "exp 25 neg log inv log" };
    static const std::string uses[] = {
        "int", "inv int", "hex", "bin byte", "not", "dms", "inv dms", "and 6 =", "or 8 =", "xor 5 =", "mod 3 =", "mod 0.1 =",
        "* 0 + 100 mod mr =", "* 0 + 100 and mr =", "* 0 + 5 lsh mr =", "* 0 + 5 inv lsh mr =", "* 0 + 2 neg x^y mr =",
        "* 0 + 8 neg inv x^y mr =", "+ hex 1 =", "hex mr", "dat hex sum", "sin", "cos", "tan", "inv sin", "inv cos", "rad sin", "rad tan",
        "inv hyp cos", "inv hyp tan", "ln", "inv ln", "sqrt", "x^2", "1/x" };
    int checked = 0, wrong = 0;
    for (const std::string &r : results) for (int n = 0; n <= 20; n += n < 5 ? 1 : 5) {
        const std::string result = std::to_string(n) + " " + r, shown = run(I, result);
        if (shown == "Error" || shown.size() - shown.find_first_of("123456789") > 20) continue;     // not in full
        const size_t e = shown.find('e');
        const std::string typed = shown[0] == '-' ? shown.substr(1) + " neg" : e == std::string::npos ? shown
                                : shown.substr(0, e) + " exp " + shown.substr(e + 2) + (shown[e + 1] == '-' ? " neg" : "");
        std::vector<std::string> got, want;
        for (std::vector<std::string> *list : { &got, &want }) {
            press("ms");                                            // the memory has the number as it is inside
            for (const std::string &use : uses) {
                press("hex qword dec deg c mr " + use);
                list->push_back(core_display());
            }
            run(I, typed);
        }
        for (size_t i = 0; i < got.size(); i++, checked++)
            if (got[i] != want[i] && wrong++ < 10)
                FAIL_CHECK(result << " " << uses[i] << ": " << got[i] << ", but " << typed << " " << uses[i] << ": " << want[i]);
    }
    CHECK(wrong == 0);
    CHECK(checked > 4000);
}

// 0.00999999... with more digits than there is room for is 0.01, and so is 0.01000...01: the 33rd digit decides
TEST_CASE("next to a power of ten")
{
    int wrong = 0;
    for (int zeros = 1; zeros <= 40; zeros++) for (const std::string sign : { "+", "-" }) for (size_t place = 30; place <= 36; place++) for (const char tail : { '4', '6' }) {
        // 1 - 4e-32 or 1 + 6e-33, divided by a power of ten: exact numbers
        const std::string typed = "1 " + sign + " " + tail + " exp " + std::to_string(place) + " neg = / 1 exp " + std::to_string(zeros) + " =", got = run(I, typed);
        press("fe");
        std::string digits = sign == "+" ? "1" + std::string(40, '0') : std::string(place - 1, '9') + std::string(40, '0');
        if (sign == "+") digits[place] = tail; else digits[place - 1] = char('0' + 10 - (tail - '0'));
        int first = sign == "+" ? zeros : zeros + 1;                                // the place of the first digit after the point
        const bool up = digits[32] >= '5';
        digits.erase(32);
        for (size_t i = 32; up && i-- > 0; ) {
            if (digits[i] != '9') { digits[i]++; break; }
            digits[i] = '0';
            if (i == 0) { digits = "1"; first--; }
        }
        digits.erase(digits.find_last_not_of('0') + 1);
        const std::string scientific = digits.substr(0, 1) + "." + digits.substr(1) + "e-" + std::to_string(first),
                          usual = int(digits.size()) + first <= 35 ? "0." + std::string(size_t(first - 1), '0') + digits : scientific;
        if ((got != usual || core_display() != scientific) && wrong++ < 10)
            FAIL_CHECK(typed << ": " << got << " and " << core_display() << ", not " << usual << " and " << scientific);
    }
    CHECK(wrong == 0);
}

TEST_CASE("whole results of up to 32 digits")
{
    std::mt19937 random(1);
    int whole = 0, wrong = 0;
    for (const char *way : { " log inv log", " ln inv ln", " inv x^3 x^3" }) for (int i = 0; i < 160; i++) {
        std::string number(1, char('1' + random() % 9));
        while (int(number.size()) < 17 + i % 16) number += char('0' + random() % 10);
        const std::string typed = number + way, shown = run(I, typed);
        if (shown != number + ".") continue;                        // the last digit is a rounding error
        whole++;
        press("int");
        if (core_display() != shown && wrong++ < 5) FAIL_CHECK(typed << " " << shown << " int " << core_display());
    }
    CHECK(wrong == 0);
    CHECK(whole > 450);
}

// Ratpack cuts long fractions. There and back again the number is the same, also for Int
TEST_CASE("many multiplications and divisions")
{
    std::mt19937 random(1);
    int whole = 0, wrong = 0;
    for (int i = 0; i < 300; i++) {
        const std::string number = std::to_string(random() % 200 + 1);
        std::string there = number, back;
        for (int steps = 8 + int(random() % 12); steps > 0; steps--) {
            const std::string x = std::to_string(random() % 9 + 1) + "." + std::to_string(random() % 900 + 100);
            const bool multiply = random() % 2;
            there += (multiply ? " * " : " / ") + x;
            back += (multiply ? " / " : " * ") + x;
        }
        const std::string typed = there + back + " =", shown = run(I, typed);
        if (shown != number + ".") continue;                        // the last digit is a rounding error
        whole++;
        press("int");
        if (core_display() != shown && wrong++ < 5) FAIL_CHECK(typed << " " << shown << " int " << core_display());
    }
    CHECK(wrong == 0);
    CHECK(whole > 270);
}

// A number with more digits than the display has keeps them all, also when the last ones shown happen to be zeros
TEST_CASE("the fraction of a long number")
{
    int wrong = 0;
    for (const std::string way : { "", "ln inv ln " })
    for (int b = 7; b < 100; b += 2) for (int a = b * 11; a < b * 100; a = a * 2 + 1) {
        const std::string typed = std::to_string(a) + " / " + std::to_string(b) + " = " + way + "mod 1 =", got = run(I, typed),
                          want = run(I, std::to_string(a % b) + " / " + std::to_string(b) + " =");
        if (got != want && wrong++ < 10) FAIL_CHECK(typed << " " << got << ", not " << want);
    }
    CHECK(wrong == 0);
}

// As F-E must show it: "-0.0012" -> "-1.2e-3", "100." -> "1.e+2"
static std::string scientific(std::string number)
{
    const size_t e = number.find('e');
    int power = e == std::string::npos ? 0 : std::stoi(number.substr(e + 1));
    const std::string sign = number[0] == '-' ? "-" : "";
    number = number.substr(sign.size(), e - sign.size());
    const size_t point = number.find('.'), first = number.find_first_of("123456789");
    if (first == std::string::npos) return "0.e+0";
    power += int(point) - int(first) - (first < point);
    number.erase(point, 1);
    number.erase(0, number.find_first_not_of('0'));
    number.erase(number.find_last_not_of('0') + 1);
    return sign + number.insert(1, ".") + (power < 0 ? "e" : "e+") + std::to_string(power);
}

// With all 32 digits. Ratpack drops one for every 0 after the point: 1 / 3e+40 was 0.e-41
TEST_CASE("F-E shows the same number")
{
    int wrong = 0;
    for (const std::string number : { "1", "7 neg", "1 / 3 =", "2 / 3 =", "1 / 7 = neg", "2 sqrt", "pi", "5 / 8 =", "999.5",
                                      "12345678901234567890123456789012", "99999999999999999999999999999999 neg", "1 - 1 exp 33 neg =" })
        for (int power = -80; power <= 80; power++) {
            const std::string typed = number + " * 1 exp " + std::to_string(std::abs(power)) + (power < 0 ? " neg =" : " ="),
                              usual = run(I, typed);
            press("fe");
            if (core_display() != scientific(usual) && wrong++ < 10) FAIL_CHECK(typed << " " << usual << " F-E " << core_display());
            press("fe");
            if (core_display() != usual && wrong++ < 10) FAIL_CHECK(typed << " " << usual << " F-E F-E " << core_display());
        }
    CHECK(wrong == 0);
}

// (-8)^(1/3) is -2, and so are (-8)^(2/6) and (-8)^(0.5/1.5): only the fraction in its lowest terms tells the sign
TEST_CASE("powers of negative numbers")
{
    for (const std::string k : { "1", "2", "3", "10", "0.5" })
    for (const int a : { 1, 2, 3, 8, 32 }) for (int p = 1; p <= 6; p++) for (int q = 1; q <= 6; q++) {
        const std::string up_k = std::to_string(p) + " * " + k, down_k = std::to_string(q) + " * " + k,
                          typed = std::to_string(a) + " neg x^y ( " + up_k + " / ( " + down_k + " ) ) =", got = run(I, typed);
        int odd = q, up = p;
        while (odd % 2 == 0 && up % 2 == 0) { odd /= 2; up /= 2; }
        CAPTURE(typed, got);
        if (odd % 2 == 0) { REQUIRE(got == "Error"); continue; }
        double value = 0;
        REQUIRE(toDouble(got, &value));
        const double want = std::pow(a, double(p) / q) * (up % 2 ? -1 : 1);
        REQUIRE(std::fabs(value - want) <= 1e-12 * std::fabs(want));
    }
}

// A whole number of 128 bits, in two's complement
struct Wide {
    std::uint32_t part[4] = {};                                     // the lowest first

    static Wide read(const std::string &s)
    {
        Wide n;
        for (char c : s) {
            if (c == '-') continue;
            std::uint64_t carry = std::uint64_t(c - '0');
            for (std::uint32_t &p : n.part) { carry += std::uint64_t(p) * 10; p = std::uint32_t(carry); carry >>= 32; }
        }
        return s[0] == '-' ? n.negated() : n;
    }
    Wide negated() const
    {
        Wide n;
        std::uint64_t carry = 1;
        for (int i = 0; i < 4; i++) { carry += std::uint32_t(~part[i]); n.part[i] = std::uint32_t(carry); carry >>= 32; }
        return n;
    }
    std::string text() const
    {
        if (part[3] >> 31) return "-" + negated().text();
        Wide n = *this;
        std::string s;
        do {
            std::uint64_t rest = 0;
            for (int i = 3; i >= 0; i--) { rest = rest << 32 | n.part[i]; n.part[i] = std::uint32_t(rest / 10); rest %= 10; }
            s.insert(s.begin(), char('0' + rest));
        } while (n.part[0] | n.part[1] | n.part[2] | n.part[3]);
        return s;
    }
};

// Everything that can be typed, up to 32 digits, against the arithmetic above
TEST_CASE("And, Or, Xor and Not in Dec")
{
    std::mt19937 random(1);
    auto number = [&] {
        Wide n;
        for (int bits = int(random() % 107), i = 0; i < 4; i++, bits -= 32)
            n.part[i] = bits >= 32 ? std::uint32_t(random()) : bits > 0 ? std::uint32_t(random()) >> (32 - bits) : 0;
        return random() % 3 ? n : n.negated();
    };
    auto keys = [](const std::string &s) { return s[0] == '-' ? s.substr(1) + " neg" : s; };
    static const std::string names[] = { "and", "or", "xor", "not" };
    int wrong = 0;
    for (int i = 0; i < 4000; i++) {
        const Wide a = number(), b = random() % 8 ? number() : a;
        const std::string x = a.text(), y = b.text(), &op = names[i % 4];
        REQUIRE(Wide::read(x).text() == x);
        Wide want;
        for (int k = 0; k < 4; k++) {
            const std::uint32_t p = a.part[k], q = b.part[k];
            want.part[k] = op == "and" ? p & q : op == "or" ? p | q : op == "xor" ? p ^ q : std::uint32_t(~p);
        }
        const std::string typed = keys(x) + " " + op + (op == "not" ? "" : " " + keys(y) + " ="), got = run(I, typed);
        if (got != want.text() + "." && wrong++ < 10) FAIL_CHECK(typed << " " << got << ", not " << want.text());
    }
    CHECK(wrong == 0);
}

// ---------- the bits of the number ----------

// "1B6B/64": the bits in Hex and how many can be pressed
static std::string bits()
{
    unsigned long long b = 123;
    const int count = core_bits(&b);
    char text[40];
    std::snprintf(text, sizeof(text), "%llX/%d", b, count);
    return text;
}

static const struct { int layout; const char *keys, *display, *line, *bits; } bitTable[] = {
    // the panel shows the whole part of the number
    { I, "", "0.", "", "0/64" },                                { I, "7019.22", "7019.22", "7019.22", "1B6B/64" },
    { S, "89.99 * 78 =", "7019.22", "89.99 * 78 =", "1B6B/64" },    { I, "0.99", "0.99", "0.99", "0/64" },
    { I, "1000 log", "3.", "log(1000)", "3/64" },               { I, "1 exp 2", "1.e+2", "1e+2", "64/64" },
    { I, "fe 5", "5.", "5", "5/64" },                           { I, "1 exp 40 neg", "1.e-40", "1e-40", "0/64" },
    // a click flips one bit, the fraction is dropped
    { I, "@0", "1.", "1", "1/64" },                             { I, "@4", "16.", "16", "10/64" },
    { I, "7019.22 @0", "7018.", "7018", "1B6A/64" },            { S, "7019.22 @0 @0", "7019.", "7019", "1B6B/64" },
    { I, "0.5 @0", "1.", "1", "1/64" },                         { I, "1. @1", "3.", "3", "3/64" },
    { I, "1 exp 2 @0", "101.", "101", "65/64" },                { I, "5 exp @0", "4.", "4", "4/64" },
    { I, "fe 5 @1", "7.e+0", "7e+0", "7/64" },                  { I, "1 @0", "0.", "", "0/64" },
    { I, "0.3 @62", "4611686018427387904.", "4611686018427387904", "4000000000000000/64" },
    // negative numbers in Dec: two's complement, and the sign stays while the highest bit is 1
    { I, "5 neg", "-5.", "-5", "FFFFFFFFFFFFFFFB/64" },         { I, "5 neg @2", "-1.", "-1", "FFFFFFFFFFFFFFFF/64" },
    { S, "5 neg @0", "-6.", "-6", "FFFFFFFFFFFFFFFA/64" },      { I, "1 neg @0", "-2.", "-2", "FFFFFFFFFFFFFFFE/64" },
    { I, "7.5 neg", "-7.5", "-7.5", "FFFFFFFFFFFFFFF9/64" },    { I, "7.5 neg @1", "-5.", "-5", "FFFFFFFFFFFFFFFB/64" },
    { I, "0.5 neg", "-0.5", "-0.5", "0/64" },                   { I, "0.5 neg @0", "1.", "1", "1/64" },
    { I, "0.5 neg @63", "9223372036854775808.", "9223372036854775808", "8000000000000000/64" },
    { I, "5 neg @63", "9223372036854775803.", "9223372036854775803", "7FFFFFFFFFFFFFFB/64" },
    { I, "5 neg @63 @63", "18446744073709551611.", "18446744073709551611", "FFFFFFFFFFFFFFFB/64" },
    { I, "9223372036854775808 neg", "-9223372036854775808.", "-9223372036854775808", "8000000000000000/64" },
    { I, "9223372036854775808 neg @0", "-9223372036854775807.", "-9223372036854775807", "8000000000000001/64" },
    { I, "9223372036854775808 neg @63", "0.", "", "0/64" },
    { I, "9223372036854775808.5 neg", "-9223372036854775808.5", "-9223372036854775808.5", "8000000000000000/64" },
    // a positive one stays positive, as after Hex and Dec
    { I, "5 @63", "9223372036854775813.", "9223372036854775813", "8000000000000005/64" },
    { I, "5 @63 @63", "5.", "5", "5/64" },                      { I, "hex 5 @63 dec", "9223372036854775813.", "9223372036854775813", "8000000000000005/64" },
    { I, "18446744073709551615 @0", "18446744073709551614.", "18446744073709551614", "FFFFFFFFFFFFFFFE/64" },
    { I, "18446744073709551615.9 @0", "18446744073709551614.", "18446744073709551614", "FFFFFFFFFFFFFFFE/64" },
    // no bits, and a click does nothing
    { I, "18446744073709551616 @0", "18446744073709551616.", "18446744073709551616", "0/0" },
    { I, "9223372036854775809 neg @0", "-9223372036854775809.", "-9223372036854775809", "0/0" },
    { I, "1 exp 30 @0", "1.e+30", "1e+30", "0/0" },             { I, "53 n! @0", "4.2748832840600255642980137533894e+69", "fact(53)", "0/0" },
    { I, "99 exp 9999 @0", "99.e+9999", "99e+9999", "0/0" },    { I, "99 exp 9999 + 1 =", "Error", "99e+9999 +", "0/0" },
    { I, "2 + 1 exp 30 @0 =", "1000000000000000000000000000002.", "2 + 1e+30 =", "0/0" },
    { S, "1 / 0 = @3", "Error", "1 / 0 =", "0/0" },             { I, "1 / 0 = c @3", "8.", "8", "8/64" },
    // after an operator the number on the display is changed and becomes the second one
    { S, "5 +", "5.", "5 +", "5/64" },                          { S, "5 + @1", "7.", "5 + 7", "7/64" },
    { S, "5 + @1 =", "12.", "5 + 7 =", "C/64" },                { S, "5 + @1 @1 =", "10.", "5 + 5 =", "A/64" },
    { I, "5 + @1 - 2 =", "10.", "5 + 7 - 2 =", "A/64" },        { I, "5 + 3 @2 =", "12.", "5 + 7 =", "C/64" },
    { I, "2 * 1 @0 =", "0.", "2 * 0 =", "0/64" },               { I, "2.5 * @0 =", "7.5", "2.5 * 3 =", "7/64" },
    { S, "200 + 10 @0 % =", "222.", "200 + 11% =", "DE/64" },   { I, "2 + 3 ce @3 =", "10.", "2 + 8 =", "A/64" },
    { I, "2 + 3 back @3 =", "10.", "2 + 8 =", "A/64" },         { I, "5 + hex @1 =", "C", "5[dec] + 7 =", "C/64" },
    // after "=" or a function a new number begins
    { S, "5 + 3 = @0", "9.", "9", "9/64" },                     { S, "5 + 3 = @0 =", "12.", "9 + 3 =", "C/64" },
    { S, "5 + 3 = @0 + 1 =", "10.", "9 + 1 =", "A/64" },        { I, "9 sqrt @2 + 1 =", "8.", "7 + 1 =", "8/64" },
    { I, "1000 log @0", "2.", "2", "2/64" },                    { I, "pi @2", "7.", "7", "7/64" },
    { I, "2 * pi @2 =", "14.", "2 * 7 =", "E/64" },             { I, "7 ms c 2 + mr @3 =", "17.", "2 + 15 =", "11/64" },
    // parentheses
    { I, "2 ( @3", "8.", "2 * (8", "8/64" },                    { I, "2 ( @3 ) =", "16.", "2 * (8) =", "10/64" },
    { I, "2 * ( 3 + @0 =", "10.", "2 * (3 + 2) =", "A/64" },    { I, "( 2 + 3 ) @0 * 2 =", "8.", "4 * 2 =", "8/64" },
    { I, "1 + ( 2 + 3 ) @0 =", "5.", "1 + 4 =", "5/64" },       { I, "5 @0 ( 3 ) =", "12.", "4 * (3) =", "C/64" },
    { I, "( @1 ) * 3 =", "6.", "(2) * 3 =", "6/64" },
    // what is typed next begins a new number, as after a function; Back, which edits typed numbers, does nothing
    { S, "12 @0 5", "5.", "5", "5/64" },                        { S, "12 @0 . 5", "0.5", "0.5", "0/64" },
    { S, "12 @0 back", "13.", "13", "D/64" },                   { S, "12 @0 neg", "-13.", "-13", "FFFFFFFFFFFFFFF3/64" },
    { I, "1 exp 2 @0 neg", "-101.", "-101", "FFFFFFFFFFFFFF9B/64" },    { S, "12 @0 ce", "0.", "", "0/64" },
    { S, "2 + 12 @0 ce 1 =", "3.", "2 + 1 =", "3/64" },         { S, "12 @0 sqrt", "3.6055512754639892931192212674705", "sqrt(13)", "3/64" },
    { I, "8 inv @0 x^2", "3.", "sqrt(9)", "3/64" },             // Inv is not used up
    { S, "12 @0 ms c mr", "13.", "13", "D/64" },                { S, "12 @0 m+ m+ mr", "26.", "26", "1A/64" },
    { I, "1 dat @1 dat sum", "4.", "4", "4/64" },
    // Hex, Oct, Bin: as many as the size has
    { I, "hex F F", "FF", "FF", "FF/64" },                      { I, "hex F F @8", "1FF", "1FF", "1FF/64" },
    { I, "hex @63", "8000000000000000", "8000000000000000", "8000000000000000/64" },
    { I, "hex dword @31", "80000000", "80000000", "80000000/32" },      { I, "hex dword 1 @32", "1", "1", "1/32" },
    { I, "hex word 1 2 3 4 @15", "9234", "9234", "9234/16" },   { I, "hex word 1 2 3 4 @16", "1234", "1234", "1234/16" },
    { I, "hex byte F F @7", "7F", "7F", "7F/8" },               { I, "hex byte F F @8", "FF", "FF", "FF/8" },
    { I, "hex byte F F @0 + 1 =", "FF", "FE + 1 =", "FF/8" },   { I, "oct 7 @3", "17", "17", "F/64" },
    { I, "bin 1 0 1 @1", "111", "111", "7/64" },                { I, "hex F F @0 1", "1", "1", "1/64" },
    { I, "hex byte 5 neg", "FB", "FB", "FB/8" },                { I, "hex byte 5 neg @0", "FA", "FA", "FA/8" },
    { I, "300 hex byte", "2C", "2C", "2C/8" },                  { I, "5 neg hex", "FFFFFFFFFFFFFFFB", "FFFFFFFFFFFFFFFB", "FFFFFFFFFFFFFFFB/64" },
    { I, "7019.22 hex", "1B6B", "1B6B", "1B6B/64" },            { I, "1 exp 30 hex", "4674EDEA40000000", "4674EDEA40000000", "4674EDEA40000000/64" },
    { I, "hex 1 2 3 4 ms byte mr", "34", "34", "34/8" },        { I, "hex F F F byte", "FF", "FF", "FF/8" },
    { I, "hex F F F F F + byte -", "FF", "FFFFF -", "FF/8" },   { I, "hex F F F F F + byte - @0", "FE", "FFFFF - FE", "FE/8" },
    { I, "32 n! + hex /", "AC18B9A580000000", "fact(32)[dec] /", "AC18B9A580000000/64" },
    { I, "hex 5 / 0 = @1", "Error", "5 / 0 =", "0/0" },         { I, "5 neg @2 hex", "FFFFFFFFFFFFFFFF", "FFFFFFFFFFFFFFFF", "FFFFFFFFFFFFFFFF/64" },
};

TEST_CASE("bits of the number")
{
    for (const auto &k : bitTable) DYNAMIC_SECTION(k.keys << (k.layout == S ? " (standard)" : "")) {
        CHECK(run(k.layout, k.keys) == k.display);
        CHECK(std::string(core_expression()) == k.line);
        CHECK(bits() == k.bits);
        run(k.layout, "");
        for (const std::string &key : splitKeys(k.keys)) { press(key); bits(); }    // looked at after every key
        CHECK(std::string(core_display()) == k.display);
        CHECK(std::string(core_expression()) == k.line);
    }
    SECTION("pasted, from the history, from the statistics, digit grouping") {
        run(S, "");
        paste("70+19=");
        CHECK(bits() == "59/64");
        press("+ 1 =");
        core_history_load(1);
        CHECK(bits() == "59/64");
        press("@0");
        CHECK(std::string(core_display()) == "88.");
        run(I, "7 dat 9 dat");
        core_stat_load(0);
        CHECK(bits() == "7/64");
        press("@3");
        CHECK(std::string(core_display()) == "15.");
        core_set_grouping(1);
        press("1234567 @0");
        CHECK(std::string(core_display()) == "1,234,566.");
        core_set_grouping(0);
    }
    SECTION("conversion") {
        run(LAYOUT_CONVERSION, "2 @0");
        CHECK(bits() == "3/64");
        core_set_layout(S);                                         // begins with 0
        CHECK(bits() == "0/64");
        press("@2");
        CHECK(std::string(core_display()) == "4.");
    }
}

// Each bit in each size: out of nothing, out of all ones and in the middle of others
TEST_CASE("every bit")
{
    static const struct { const char *keys; int base, size; } modes[] = {
        { "dec", 10, 64 }, { "hex", 16, 64 }, { "oct", 8, 64 }, { "bin", 2, 64 }, { "hex dword", 16, 32 }, { "bin word", 2, 16 }, { "oct byte", 8, 8 } };
    auto text = [](unsigned long long n, int base) {
        std::string s;
        do s.insert(s.begin(), "0123456789ABCDEF"[n % unsigned(base)]); while (n /= unsigned(base));
        return s;
    };
    for (const auto &m : modes) for (const unsigned long long whole : { 0ULL, ~0ULL, 0x123456789ABCDEFULL }) {
        const unsigned long long start = m.size == 64 ? whole : whole & ((1ULL << m.size) - 1);
        const std::string point = m.base == 10 ? "." : "";
        for (int n = 0; n < 64; n++) {
            CAPTURE(m.keys, start, n);
            run(I, m.keys);
            paste(text(start, m.base).c_str());
            REQUIRE(core_display() == text(start, m.base) + point);
            REQUIRE((core_press(IDC_BIT_FIRST + n) != 0) == (n < m.size));
            REQUIRE(core_display() == text(n < m.size ? start ^ (1ULL << n) : start, m.base) + point);
            press("@" + std::to_string(n));
            REQUIRE(core_display() == text(start, m.base) + point);
        }
    }
}

// The whole part of a text like -1.25 or 1.e+40, calculated here
struct Shown {
    bool none = false, negative = false;                            // an error or too large; less than zero
    unsigned long long value = 0;

    explicit Shown(std::string s, int base)
    {
        if (s == "Error") { none = true; return; }
        if (s[0] == '-') { negative = true; s.erase(0, 1); }
        long exponent = 0;
        const size_t e = base == 10 ? s.find('e') : std::string::npos;
        if (e != std::string::npos) { exponent = std::atol(s.c_str() + e + 1); s.erase(e); }
        const size_t point = s.find('.');
        long digits = long(point == std::string::npos ? s.size() : point) + exponent;
        if (point != std::string::npos) s.erase(point, 1);
        for (long i = 0; i < digits && !none; i++) {
            const char c = i < long(s.size()) ? s[size_t(i)] : '0';
            const unsigned digit = unsigned(c <= '9' ? c - '0' : c - 'A' + 10);
            none = value > (~0ULL - digit) / unsigned(base);
            value = value * unsigned(base) + digit;
        }
        if (negative && value > 1ULL << 63) none = true;
        if (value == 0) negative = false;
    }
    unsigned long long bits() const { return negative ? 0 - value : value; }
};

// Any keys and clicks: the panel is the number on the display, and a click changes one bit of it and nothing else
TEST_CASE("the bits are the number on the display")
{
    static const char *const keys[] = {
        "0", "1", "2", "3", "5", "7", "9", "9", ".", "A", "F", "exp", "neg", "neg", "back", "ce", "c", "+", "-", "*", "/", "mod", "and", "or",
        "xor", "lsh", "x^y", "=", "=", "(", ")", "sqrt", "x^2", "inv", "log", "ln", "sin", "1/x", "n!", "int", "not", "%", "pi", "ms", "mr",
        "m+", "hex", "dec", "dec", "oct", "bin", "byte", "word", "dword", "qword", "fe", "dms", "rad", "deg", "dat", "ave" };
    std::mt19937 random(1);
    int looks = 0, clicks = 0, negatives = 0, none = 0, wrong = 0;
    auto base = [] { return core_checked(IDC_RADIO_HEX) ? 16 : core_checked(IDC_RADIO_OCT) ? 8 : core_checked(IDC_RADIO_BIN) ? 2 : 10; };
    auto size = [&] {
        return base() == 10 || core_checked(IDC_RADIO_QWORD) ? 64 : core_checked(IDC_RADIO_DWORD) ? 32 : core_checked(IDC_RADIO_WORD) ? 16 : 8;
    };
    for (int i = 0; i < 3000; i++) {
        run(random() % 3 ? I : S, "");
        std::string typed;
        for (int n = 4 + int(random() % 16); n > 0; n--) {
            const std::string before = core_display();
            const Shown old(before, base());
            if (random() % 4) {
                const std::string key = keys[random() % (sizeof(keys) / sizeof(keys[0]))];
                press(key);
                typed += key + " ";
            } else {
                const int bit = int(random() % (random() % 3 ? 8 : 64));
                typed += "@" + std::to_string(bit) + " ";
                const bool possible = !old.none && bit < size(), pressed = core_press(IDC_BIT_FIRST + bit) != 0;
                const Shown now(core_display(), base());
                const unsigned long long want = old.bits() ^ (1ULL << bit);
                const bool negative = old.negative && want >> 63;
                clicks++;
                negatives += old.negative;
                const bool right = !possible ? !pressed && core_display() == before
                                 : pressed && !now.none && now.bits() == want && now.negative == negative;
                if (!right && wrong++ < 10) FAIL_CHECK(typed << "-> " << core_display());
            }
            const Shown now(core_display(), base());
            unsigned long long b = 0;
            const int count = core_bits(&b);
            looks++;
            none += now.none;
            if ((count != (now.none ? 0 : size()) || (!now.none && b != now.bits())) && wrong++ < 10)
                FAIL_CHECK(typed << "-> " << core_display() << " " << bits());
        }
    }
    CHECK(wrong == 0);
    CHECK(looks > 30000);
    CHECK(clicks > 8000);
    CHECK(negatives > 200);
    CHECK(none > 2000);
}

// What a window can show
static std::string everything()
{
    std::string all = std::string(core_display()) + "|" + core_expression() + "|" + core_paren() + "|" + core_memory() + "|" + bits();
    for (int i = 0; i < CORE_STACK; i++) all += std::string("|") + core_stack(i);
    for (int i = 0; i < core_history_count(); i++) all += std::string("|") + core_history_expression(i) + " = " + core_history_result(i);
    for (int i = 0; i < calc_stat_count(); i++) {
        char text[300];
        core_stat_text(i, text, sizeof(text));
        all += std::string("|") + text;
    }
    for (int id = IDC_RADIO_HEX; id <= IDC_BUTTON_XrY; id++) all += char('0' + (core_enabled(id) ? 1 : 0) + (core_visible(id) ? 2 : 0) + (core_checked(id) ? 4 : 0));
    return all;
}

// A window reads all of it after every key. The calculator is the same without that
TEST_CASE("looking changes nothing")
{
    static const char *const keys[] = {
        "0", "1", "2", "3", "7", "9", ".", "A", "exp", "neg", "back", "ce", "+", "-", "*", "/", "mod", "and", "lsh", "x^y", "=", "=", "=", "(", ")",
        "sqrt", "x^2", "inv", "log", "sin", "1/x", "n!", "int", "not", "%", "pi", "ms", "mr", "m+", "hex", "hex", "dec", "dec", "oct", "byte", "word", "fe",
        "@0", "@5", "dat", "ave", "swap", "drop", "51 n!", "51 n!", "99 exp 9999" };
    std::mt19937 random(1);
    int wrong = 0;
    for (int i = 0; i < 800; i++) {
        const int layouts[] = { S, I, LAYOUT_CONVERSION, LAYOUT_RPN, LAYOUT_RPN }, layout = layouts[random() % 5];
        std::vector<std::string> session, seen[2];
        for (int n = 4 + int(random() % 16); n > 0; n--) session.push_back(keys[random() % (sizeof(keys) / sizeof(keys[0]))]);
        for (const bool look : { false, true }) {
            run(layout, "");
            for (const std::string &k : session) {
                press(k);
                if (look) { everything(); everything(); }
                seen[look].push_back(core_display());
            }
            seen[look].push_back(everything());
        }
        if (seen[0] == seen[1] || wrong++ >= 5) continue;
        std::string typed;
        for (const std::string &k : session) typed += k + " ";
        FAIL_CHECK("mode " << layout << ": " << typed);
    }
    CHECK(wrong == 0);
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
    { "9 exp 9999 * 10 =", "Error" },     { "9 exp 9999 * 10 = hex", "0" },     { "9 exp 9999 x^2 hex dec", "0." },
    { "1 / 0 = rad", "Error" },           { "1 / 0 = rad 5", "Error" },         { "1 / 0 = rad + 3 =", "Error" },
    { "1 / 0 = deg =", "Error" },         { "1 / 0 = grad sqrt", "Error" },     { "0 ln rad ms c mr", "0." },
    { "1 / 0 = 5 dec 7", "Error" },       { "hex 5 / 0 = hex 7", "Error" },     // the same base again changes nothing
    { "1 / 0 = rad ce 5 + 3 =", "8." },   { "1 / 0 = rad c pi cos", "-1." },    // the angle is switched all the same
    { "5 + 0 ln c 3 =", "3." },           { "5 + 0 ln hex 3 =", "3" },          { "5 + 0 ln hex dec 3 =", "3." },
    { "hex 5 + 7 / 0 - byte 3 =", "3" },  { "5 + ( 0 ln hex 3 ) =", "3" },
    { "1 / 0 = exp", "Error" },           { "0 1/x exp", "Error" },             { "0 1/x rad", "Error" },   { "0 1/x mc", "Error" },
    { "0 1/x )", "Error" },               { "0 1/x fe", "Error" },              { "7 dat c s exp", "Error" },
    { "0 1/x inv ms", "Error" },          { "2 ms 0 1/x dec mr", "Error" },
};

TEST_CASE("after an error")
{
    for (const auto &k : errors) DYNAMIC_SECTION(k.keys) CHECK(run(I, k.keys) == k.expected);
    SECTION("the word may be any") {
        for (const std::string word : { "Ошибка", "0", "-1" }) for (const auto &k : errors) {
            prepare();
            core_set_layout(I);
            core_stat_open(1);
            core_set_error_text(word.c_str());
            press(k.keys);
            CAPTURE(word, k.keys);
            CHECK(core_display() == (std::string(k.expected) == "Error" ? word : k.expected));
        }
    }
}

TEST_CASE("after an error: paste, mode, statistics, history")
{
    run(I, "1 / 0 =");
    paste("2+3=");                         // pasting begins with CE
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

static std::string number()                                 // on the display, without the point at the end
{
    char text[1100];
    core_copy_text(text, sizeof(text));
    return text;
}

// 9.9e+10000 cannot be calculated with, but it can be typed, and then corrected. No key may go on as if it was another number
TEST_CASE("a typed number that is too large")
{
    std::vector<int> keys = { IDC_BUTTON_SWAP, IDC_BUTTON_DROP };
    for (int key = IDC_RADIO_HEX; key <= IDC_BUTTON_XrY; key++) keys.push_back(key);
    for (const int layout : { S, I, int(LAYOUT_CONVERSION), int(LAYOUT_RPN) }) for (const int key : keys) {
        run(layout, "7 ms 2 dat 99 exp 9999");
        core_press(key);
        CAPTURE(layout, key, core_display());
        REQUIRE(calc_stat_count() == 1);
        press("c");
        REQUIRE(number() == "0");
        REQUIRE(std::string(core_expression()) == "");
        press("dec mr");
        REQUIRE(number() == (key == IDC_BUTTON_MC ? "0" : "7"));
    }
    CHECK(run(I, "99 exp 9999 back back") == "99.e+99");
    CHECK(run(I, "5 ms 2 + 99 exp 9999 mr =") == "7.");     // these take its place
    CHECK(run(I, "2 + 99 exp 9999 pi =") == run(I, "2 + pi ="));
    CHECK(run(I, "5 dat 2 + 99 exp 9999 ave =") == "7.");
    run(LAYOUT_CONVERSION, "99 exp 9999");
    core_convert(4, 0, 1);
    CHECK(std::string(core_display()) == "Error");
    press("c 5");
    CHECK(std::string(core_display()) == "5.");
}

// Nor is there such a Hex number as 51!; it stays where it was
TEST_CASE("a number that is too large for another base")
{
    const std::string large = run(I, "51 n! =");
    CHECK(large == "1.5511187532873822802242430164693e+66");
    press("ms dat hex");
    CHECK(std::string(core_display()) == "Error");
    press("c mr");
    CHECK(std::string(core_display()) == "Error");
    press("c 5 inv ms");
    CHECK(std::string(core_display()) == "Error");
    press("c");
    core_history_load(0);
    CHECK(std::string(core_display()) == "Error");
    press("c");
    core_stat_load(0);
    CHECK(std::string(core_display()) == "Error");
    core_stat_load(0);                                      // the error does not hide itself
    CHECK(std::string(core_display()) == "Error");
    press("c dec mr");
    CHECK(core_display() == large);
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
    { S, "55 + 19 neg % = =", "44.55 + (-10.45) = 34.1", 2 },   { I, "1 exp 9 9 9 9 * 10 =", "", 0 },
    { I, "5 neg * hex 2 =", "(-5)[dec] * 2 = FFFFFFFFFFFFFFF6", 1 },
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
    { "grad 1 sin", "sin grad(1)" },      { "rad 1 inv tan", "atan rad(1)" },   { "rad 1 hyp sin", "sinh(1)" },
    { "grad 1 inv hyp tan", "atanh(1)" }, { "rad 1 ln", "ln(1)" },              { "grad 1 log", "log(1)" },
    { "inv pi", "2\xCF\x80" },            { "0 int rad exp 5", "0e+5" },        { "hex 1 2 3 4 not word", "EDCB" },
    { "9 sqrt 5", "5" },                  { "2 + 9 sqrt 5", "2 + 5" },          { "2 + sqrt", "2 + sqrt(2)" },
    { "9 sqrt fe", "sqrt(9)" },           { "9 sqrt ms", "sqrt(9)" },           { "7 ms 9 sqrt inv ms", "7" },
    { "9 sqrt inv m+", "sqrt(9)" },       { "( 2 + 3 ) pi * 2", "\xCF\x80 * 2" },
    // percent
    { "200 + 10 %", "200 + 10%" },        { "200 * 10 %", "200 * 10%" },        { "5 + 200 * 10 %", "5 + 200 * 10%" },
    { "200 + 10 % -", "200 + 10% -" },    { "200 + ( 5 + 5 ) %", "200 + (5 + 5)%" }, { "200 + 5 = 10 %", "20.5" },
    { "200 + 5 neg %", "200 + (-5)%" },   { "200 + ( 5 + 5 ) % * 2 =", "200 + (5 + 5)% * 2 =" }, { "55 + 19 neg % = =", "44.55 + (-10.45) =" },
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
    { "2 + 3 = hex dec", "5" },           { "2 + 3 = hex + 1", "5 + 1" },       { "2 + 3 = hex (", "(" },
    { "2 + 3 = hex =", "5 + 3[dec] =" },  { "2 + 3 = hex x^2", "sqr(5)" },      { "hex 1 2 3 3 + 1 = byte (", "(" },
    { "5 - 5 = hex - 3", "-3" },          { "5 - 5 = hex (", "(" },             { "5 - 5 = hex x^2", "sqr(0)" },
    { "5 - 5 = hex =", "0 - 5[dec] =" },  { "0 int = hex =", "" },              { "hex A + 1 = dec fe", "1.1e+1" },
    // other number bases
    { "hex F F + 1 =", "FF + 1 =" },      { "10 + hex", "10[dec] +" },          { "10 + 15 hex", "10[dec] + F" },
    { "10 + hex A =", "10[dec] + A =" },  { "hex 1 2 3 4 byte", "34" },         { "hex F + byte", "F +" },
    { "hex 1 2 3 3 + 1 = byte", "34" },   { "hex F + 1 = byte", "F + 1 =" },
    { "hex F F + dec", "FF[hex] +" },     { "oct 7 7 + dec 1 =", "77[oct] + 1 =" }, { "bin 1 1 + dec 1 =", "11[bin] + 1 =" },
    { "9 sqrt hex", "3" },                { "2 + 9 sqrt hex", "2[dec] + 3" },   { "200 + 5 % hex", "200[dec] + A" },
    { "2 + 3 * hex 4 =", "2[dec] + 3[dec] * 4 =" }, { "2 * 3 + hex 4 =", "(2 * 3)[dec] + 4 =" },
    { "( 2 + 3 ) * hex 4 =", "(2 + 3)[dec] * 4 =" }, { "2 * ( 9 sqrt hex ) =", "2[dec] * (3) =" },
    { "hex F F + oct dec 1 =", "FF[hex] + 1 =" },   { "hex F F + oct 1 + dec 1 =", "(FF[hex] + 1)[oct] + 1 =" },   // each is marked once
    { "5 neg + hex 3 =", "(-5)[dec] + 3 =" },       { "5 neg x^y hex 2 =", "(-5)[dec] ^ 2 =" },
    { "5 + 3 neg = hex =", "2 + (-3)[dec] =" },     { "- 3 x^y hex 2 =", "-3[dec] ^ 2 =" },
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
    { "53 n! hex", "fact(53)" },          { "2 + 53 n! hex", "2 + fact(53)" },  { "53 n! = hex", "fact(53) =" }, // too large for Hex
};

static std::string line() { return core_expression(); }

TEST_CASE("expression line")
{
    for (const auto &l : lines) DYNAMIC_SECTION(l.keys) { run(I, l.keys); CHECK(line() == l.expected); }
}

TEST_CASE("expression line: the names of all functions")
{
    static const struct { const char *keys, *name; bool angle; } table[] = {
        { "sin", "sin", true },     { "inv sin", "asin", true },    { "hyp sin", "sinh", false },   { "inv hyp sin", "asinh", false },
        { "cos", "cos", true },     { "inv cos", "acos", true },    { "hyp cos", "cosh", false },   { "inv hyp cos", "acosh", false },
        { "tan", "tan", true },     { "inv tan", "atan", true },    { "hyp tan", "tanh", false },   { "inv hyp tan", "atanh", false },
        { "ln", "ln", false },      { "inv ln", "e^", false },      { "log", "log", false },        { "inv log", "10^", false },
        { "x^2", "sqr", false },    { "inv x^2", "sqrt", false },   { "x^3", "cube", false },       { "inv x^3", "cbrt", false },
        { "sqrt", "sqrt", false },  { "1/x", "1/", false },         { "n!", "fact", false },        { "not", "not", false },
        { "int", "int", false },    { "inv int", "frac", false },   { "dms", "dms", false },        { "inv dms", "degrees", false } };
    for (const auto &f : table) for (const std::string unit : { "deg", "rad", "grad" }) {
        run(I, unit + " 1 " + f.keys);
        CHECK(line() == f.name + (f.angle && unit != "deg" ? " " + unit : "") + "(1)");
    }
}

TEST_CASE("expression line: other ways to change the number")
{
    run(I, "");
    paste("(2+3)*4");
    CHECK(line() == "(2 + 3) * 4");
    for (const char *text : { "2-(-3)", "-3+5", "-(2+3)*(-4)", "(-3)" }) {
        press("c");
        paste(text);
        std::string got = line();
        got.erase(std::remove(got.begin(), got.end(), ' '), got.end());
        CHECK(got == text);
    }
    press("c");
    paste("2(3+4)(5)");
    CHECK(line() == "2 * (3 + 4) * (5)");
    press("c");
    paste("(2+3)*4");
    paste("=");                                        // pasting begins with CE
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

    run(I, "2 + 3 =");                                      // another mode begins with 0, as the standard one does
    core_set_layout(S);
    CHECK(std::string(core_display()) == "0.");
    CHECK(line() == "");
    run(I, "fe 5 =");
    core_set_layout(S);
    press("5 =");
    CHECK(std::string(core_display()) == "5.");
    run(I, "hex byte");
    core_set_layout(S);
    core_set_layout(I);
    press("hex 1 F F");
    CHECK(std::string(core_display()) == "1FF");
    run(I, "hex F F +");
    core_set_layout(S);
    press("1 =");
    CHECK(line() == "FF[hex] + 1 =");
    CHECK(std::string(core_display()) == "256.");

    run(I, "( 5 + 3");                                      // it puts 0 in place of the number, no more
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

// A text of more than 1000 characters is replaced by the value; the calculation is the same
TEST_CASE("expression line: a very long calculation")
{
    auto ones = [](int n) { std::string s; while (n--) s += " + 1"; return s; };
    run(I, "");
    for (int i = 1; i <= 1000; i++) {
        press("1 +");
        if (i == 250) CHECK(line() == "1" + ones(249) + " +");
        if (i == 251) CHECK(line() == "251 +");
    }
    CHECK(line() == "751" + ones(249) + " +");
    press("* 2 =");
    CHECK(line() == "(751" + ones(249) + ") * 2 =");
    CHECK(std::string(core_display()) == "2000.");
    run(I, "");
    for (int i = 1; i <= 251; i++) press("1 +");
    press("* 2 =");
    CHECK(line() == "251 * 2 =");                               // it is a number now, without parentheses

    run(I, "9 sqrt");
    for (int i = 0; i < 76; i++) press("neg int");              // int(negate(...)): 13 characters more
    CHECK(line().size() == 7 + 76 * 13);
    press("neg int");
    CHECK(line() == "-3");
    press("+ 2 =");
    CHECK(line() == "-3 + 2 =");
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

    run(I, "");
    for (int i = 0; i < 1000; i++) press("(");
    CHECK(std::string(core_paren()) == "(=1000");
    press("5 =");
    CHECK(std::string(core_display()) == "5.");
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

// A number that was calculated in another base or size is put on the display as it would be converted there
TEST_CASE("loading into another number base")
{
    static const struct { const char *keys, *base, *display, *twice; } table[] = {
        { "1.5", "hex", "1", "2" },           { "300", "hex byte", "2C", "58" },    { "hex 1 2 3 4", "byte", "34", "68" },
        { "7 neg", "hex byte", "F9", "F2" },  { "hex F F", "dec", "255.", "510." }, { "hex F F", "bin", "11111111", "111111110" },
        { "1.5", "hex dec", "1.5", "3." } };
    for (const auto &t : table) DYNAMIC_SECTION(t.keys << " " << t.base) for (const bool history : { true, false }) {
        run(I, std::string(t.keys) + " + 0 = dat ce " + t.base);
        if (history) core_history_load(0); else core_stat_load(0);
        CHECK(std::string(core_display()) == t.display);
        press("+ =");
        CHECK(std::string(core_display()) == t.twice);
    }
    run(I, "hex 1 2 3 4 + 0 = byte");
    core_history_load(0);
    press("word");
    CHECK(std::string(core_display()) == "34");             // the rest is not hidden, it is not there
}

TEST_CASE("statistics: the collected numbers")
{
    auto texts = [] {
        std::string all;
        for (int i = 0; i < calc_stat_count(); i++) {
            char text[300];
            core_stat_text(i, text, sizeof(text));
            all += std::string(text) + " ";
        }
        return all;
    };
    run(I, "1.5 dat 2 dat hex F F dat dec 4 dat");
    CHECK(texts() == "1.5 2 FF 4 ");                        // each in its own base
    char none[10] = "x";
    core_stat_text(4, none, sizeof(none));                  // there are only four of them
    CHECK(std::string(none) == "");
    core_stat_load(4);
    CHECK(std::string(core_display()) == "4.");
    core_stat_delete(4);
    CHECK(calc_stat_count() == 4);
    core_stat_load(2);
    CHECK(std::string(core_display()) == "255.");
    core_stat_delete(3);                                    // the last one
    CHECK(texts() == "1.5 2 FF ");
    core_stat_delete(0);                                    // the first one
    CHECK(texts() == "2 FF ");
    press("5 dat");
    core_stat_delete(1);                                    // one in the middle
    CHECK(texts() == "2 5 ");
    press("sum");
    CHECK(std::string(core_display()) == "7.");
    core_stat_clear();
    CHECK(texts() == "");
    press("sum");
    CHECK(std::string(core_display()) == "0.");
    press("8 dat");
    CHECK(texts() == "8 ");
    core_stat_delete(0);
    CHECK(calc_stat_count() == 0);
}

TEST_CASE("statistics against the definitions")
{
    std::mt19937 r(11);
    for (int i = 0; i < 300; i++) {
        const bool hex = i % 4 == 3;
        const int n = i < 4 ? 1 : 2 + int(r() % 9);
        std::vector<double> x;
        std::string keys = hex ? "hex " : "";
        for (int k = 0; k < n; k++) {
            char number[20];
            const int v = int(r() % 100000);
            const bool minus = !hex && r() % 3 == 0;
            snprintf(number, sizeof(number), hex ? "%X" : "%d", v);
            for (const char *c = number; *c; c++) keys += std::string(1, *c) + " ";
            if (!hex) keys += "/ 1 0 0 = ";
            keys += minus ? "neg dat " : "dat ";
            x.push_back((hex ? v : v / 100.0) * (minus ? -1 : 1));
        }
        double sum = 0, squares = 0, deviations = 0;
        for (double v : x) { sum += v; squares += v * v; }
        for (double v : x) deviations += (v - sum / n) * (v - sum / n);
        const struct { const char *keys; double expected; } results[] = {
            { "sum", sum }, { "inv sum", squares }, { "ave", sum / n }, { "inv ave", squares / n },
            { "inv s", std::sqrt(deviations / n) }, { "s", std::sqrt(deviations / (n - 1)) } };
        for (const auto &t : results) {
            const std::string shown = run(I, keys + t.keys);
            INFO(keys << t.keys << ": " << shown);
            CHECK(!core_checked(IDC_CHECK_INV));
            if (n == 1 && !std::strcmp(t.keys, "s")) { CHECK(shown == "Error"); continue; }     // it needs two numbers
            double got = 0;
            if (hex) got = double(std::stoull(shown, nullptr, 16));
            else     REQUIRE(toDouble(shown, &got));
            if (hex) CHECK(got == std::floor(t.expected + 1e-9));                               // a whole number
            else     CHECK(std::fabs(got - t.expected) <= 1e-13 * std::max(1.0, squares));
        }
    }
}

TEST_CASE("a constant takes the place of the number")
{
    static const struct { const char *keys, *display, *line; } table[] = {
        { "", "299792458.", "c" },            { "7", "299792458.", "c" },           { "1.5 exp 3", "299792458.", "c" },
        { "9 sqrt", "299792458.", "c" },      { "9 sqrt rad", "299792458.", "c" },  { "9 sqrt fe", "2.99792458e+8", "c" },
        { "2 + 3 =", "299792458.", "c" },     { "2 + 3", "299792458.", "2 + c" },   { "2 +", "299792458.", "2 + c" },
        { "( 2 + 3 )", "299792458.", "c" },   { "7 ms c mr", "299792458.", "c" },   { "1 / 0 =", "Error", "1 / 0 =" },
        { "0 1/x", "Error", "1/(0)" },        { "hex 7", "7", "7" } };
    for (const auto &t : table) DYNAMIC_SECTION(t.keys) {
        run(I, t.keys);
        core_constant("c", "299792458");
        CHECK(std::string(core_display()) == t.display);
        CHECK(line() == t.line);
    }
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
    core_set_locale(".", " ");
    CHECK(std::string(core_display()) == "-1 234 567.891");

    static const struct { const char *keys, *display; } table[] = {
        { "", "0." },                         { "1 2 3", "123." },                  { "1 2 3 4", "1,234." },            { "1 2 3 neg", "-123." },
        { "1 2 3 4 5 6 neg", "-123,456." },   { "1 2 3 4 5 6 7 . 8 9 0 1", "1,234,567.8901" },  { "0 . 1 2 3 4 5", "0.12345" },
        { "1 2 3 4 5 exp 6", "12,345.e+6" },  { "fe 1 2 3 4 . 5", "1,234.5" },      { "fe 1 2 3 4 . 5 =", "1.2345e+3" },
        { "1 exp 5 0 =", "1.e+50" },          { "1 2 3 4 back", "123." },           { "1 0 0 0 1/x", "0.001" },         { "1 / 0 =", "Error" },
        { "hex 1 2 3 4", "1234" },            { "hex 1 2 3 4 5", "1 2345" },        { "hex 0 not", "FFFF FFFF FFFF FFFF" },
        { "oct 1 2 3", "123" },               { "oct 1 2 3 4 5 6 7", "1 234 567" }, { "bin 1 0 1 0", "1010" },
        { "bin 1 0 1 0 1 0 1 0 1", "1 0101 0101" } };
    for (const auto &t : table) DYNAMIC_SECTION(t.keys) {
        prepare();
        core_set_layout(I);
        core_set_grouping(1);
        press(t.keys);
        CHECK(std::string(core_display()) == t.display);
        core_set_grouping(0);
        std::string plain = t.display;
        plain.erase(std::remove_if(plain.begin(), plain.end(), [](char c) { return c == ',' || c == ' '; }), plain.end());
        CHECK(core_display() == plain);
    }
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

// Nothing may crash, hang (most useful with -DSANITIZE=ON) or get stuck: C clears everything, and after CE one can type
TEST_CASE("100,000 random key presses")
{
    std::uint32_t seed = 12345;
    auto rnd = [&seed](int n) { seed = seed * 1664525u + 1013904223u; return int((seed >> 8) % std::uint32_t(n)); };
    prepare();
    for (int i = 0; i < 100000; i++) {
        const int r = rnd(420);
        if (r == 0) core_set_layout(rnd(4));
        else if (r == 1) core_set_grouping(rnd(2));
        else if (r == 2) core_stat_open(rnd(2));
        else if (r == 3) {
            const int category = rnd(int(conv_table_len)), from = rnd(4), to = rnd(4);
            core_convert(category, from, to);
        }
        else if (r < 14) core_press(IDC_BIT_FIRST + rnd(64));
        else if (r < 24) core_press(rnd(2) ? IDC_BUTTON_SWAP : IDC_BUTTON_DROP);
        else if (r < 200) core_press(IDC_BUTTON_7 + rnd(14));
        else if (r < 212) {
            press("ce 1");
            if (number() != "1") FAIL("after press " << i << " CE and 1 is " << number());
        }
        else if (r < 220) {
            press("c");
            if (number() != "0" || *core_expression() || *core_paren()) FAIL("after press " << i << " C leaves " << number() << " " << core_expression());
        }
        else core_press(IDC_RADIO_HEX + rnd(IDC_BUTTON_XrY - IDC_RADIO_HEX + 1));
        if (!*core_display() || !*core_stack(rnd(3))) FAIL("empty display after press " << i);
    }
}
