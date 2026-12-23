# Comparison with the Windows XP calculator

`calc.exe` 5.1.2600 was run under Wine and its buttons were pressed by a program (`tools/xpdrive.c`); the display was
recorded after every key. The recording is `tests/xp.txt`, and `test_xp` replays it on every test run. `calc.exe` itself
belongs to Microsoft and is not included.

There are about 3000 examples: functions, arithmetic, parentheses, powers, percent, memory, Hex / Oct / Bin.
Error messages are treated as equal whatever their text.

## Where Calc32 differs on purpose

| Input | XP | Calc32 | Why |
|---|---|---|---|
| `2 + 2 * 2 =`, standard mode | 8 | 6 | operator precedence |
| `200 * 10 % =` | 4000 | 20 | XP applies the percentage, then multiplies again |
| `646 / 1 % =` | 100 | 64600 | the same with division |
| `1 +/- Inv x^3` | error | -1 | the root exists |
| Hex: `1B - F4E =`, then Dec | 18446744073709547725 | -3891 | the result is negative |
| Hex: `B Xor F688 / A5DAC3 =` | 0 | B | XP loses the first number if the quotient is a fraction |
| Hex: `9506 And 8D - 572C Xor D =` | FFFFFFFFFFFFEBF7 | 810D | XP does not convert the negative number to two's complement |
| `5 - 4 * 3 *` | 3 | 12 | XP shows the intermediate product only at the outer level; the final result is the same |

In the recording these places are written as `XP -> Calc32`.

## Repeating the recording

    i686-w64-mingw32-gcc -O2 -municode -DUNICODE -D_UNICODE -static -s -o xpdrive.exe tools/xpdrive.c -lversion
    wine xpdrive.exe calc.exe sessions.txt result.txt

A line of `sessions.txt` is `0;` (standard) or `1;` (scientific) and the keys separated by spaces, as in `tests/xp.txt`.
