# Comparison with the Windows XP calculator

`calc.exe` 5.1.2600 was run under Wine and its buttons were pressed by a program (`tools/xpdrive.c`); the display was
recorded after every key. The recording is `tests/xp.txt`, and `test_xp` replays it on every test run. `calc.exe` itself
belongs to Microsoft and is not included.

There are about 6500 examples: typing, functions, arithmetic, parentheses, powers, percent, memory, F-E, dms, degrees, radians and grads,
Hex / Oct / Bin with all sizes, statistics.
Error messages are treated as equal whatever their text.

## Where Calc32 differs on purpose

| Input | XP | Calc32 | Why |
|---|---|---|---|
| `2 + 2 * 2 =`, standard mode | 8 | 6 | operator precedence |
| `200 * 10 % =` | 4000 | 20 | XP applies the percentage, then multiplies again |
| `646 / 1 % =` | 100 | 64600 | the same with division |
| `1 +/- Inv x^3` | error | -1 | the root exists |
| Hex: `B Xor F688 / A5DAC3 =` | 0 | B | XP loses the first number if the quotient is a fraction |
| Hex: `9506 And 8D - 572C Xor D =` | FFFFFFFFFFFFEBF7 | 810D | XP does not convert the negative number to two's complement |
| `5 - 4 * 3 *` | 3 | 12 | XP shows the intermediate product only at the outer level; the final result is the same |
| `2 ( 3 ) =` | 3 | 6 | the number before a parenthesis is not lost |
| `5 + 3 = 7 =` | 11 | 10 | both repeat `+ 3`, but XP on the old sum, not on the 7 that has been typed |
| `5 + +/-` | 0 | -5 | the key works on the number on the display; the same with F-E, MS, Deg / Rad / Grad and the sizes |
| `9 / 0 = Hex` | error | 0 | another number base clears an error |
| Hex: `C +/-` | -C, then F4 | F4 | the same number; XP shows the minus sign until the next key |
| Hex: `1 Lsh FFFFFFFF =` | error | 0 | all bits have been moved out; XP refuses to move by more than 100000 |
| Hex: `F2 / FFF0 = Not` | 0 | FFFF | a fraction is 0 in Hex, and its inverse has all bits |
| `1.5 MS Hex MR Dec` | 1.5 | 1 | XP drops the fraction in Hex, too, except after MR |
| `77.53 MS Oct Byte MR` | 16 | 115 | XP loses digits of a number with a fraction |
| `5 MS 3 Inv MS` | 3 | 5 | Inv with MS exchanges the number and the memory, with M+ subtracts: additions of ReactOS |

In the recording these places are written as `XP -> Calc32`.

## Repeating the recording

    i686-w64-mingw32-gcc -O2 -municode -DUNICODE -D_UNICODE -static -s -o xpdrive.exe tools/xpdrive.c -lversion
    wine xpdrive.exe calc.exe sessions.txt result.txt

A line of `sessions.txt` is `0;` (standard) or `1;` (scientific) and the keys separated by spaces, as in `tests/xp.txt`.
