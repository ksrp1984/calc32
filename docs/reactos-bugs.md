# ReactOS Calc bugs fixed in Calc32

Found by comparing the port with the original running under Wine.
Version: ReactOS commit `2f40c31e5e7cbee91ebfa69e0c4394455198c664`, `base/applications/calc`.

| Input | ReactOS | Calc32 |
|---|---|---|
| `360 sin` (degrees) | 1 | 0 |
| `(1 + 2) + (3 + 4) + (5 * 6) =` | 30 | 40 |
| `10 + 0 / 7 =` | 0 | 10 |
| `10 * (1 + 1) * (2 + 1) =` | 6 | 60 |
| `10 Inv log` (10^10) and other even powers | Error | 10000000000 |
| `5 M+ 5 M+ MR` | 4.6e+18 | 10 |
| `5 MS`, Hex, `MR` | raw bits of the double | 5 |
| `5 %`, then `3 + 4 =` | 3.12 | 7 |
| `9 Sqrt 5` | 35 | 5 |
| `5 + 2`, Back, `=` | 10 | 5 |
| `5 F-E`, CE, `+ 1 =` | 6 | 1 |
| `1 / 0 =`, Radians, `+ 5 =` | 5 | Error |
| `2 - (- 3) =` | -1 | 5 |
| `(2) (3) =` | 3 | 6 |
| Hex: `2 x^y 3 =` | crash | 8 |
| `5 Mod`, switch to standard mode, `3 %` | crash | Error |
| `2 Sqrt`, `x^2` | 2.00000000000001 | 2 |
| `0.1 + 0.2 - 0.3 =` | 5.55e-17 | 0 |

The first three after the sine have one cause: an operator pressed after `)`, `MR` or a lone `0` discards the pending operation.
Calc32 1.0 had this bug too; it was found by comparing with the Windows XP calculator and fixed in 1.0.1.

The three from Back on have one cause as well: the display and the number inside do not agree, and the next operation takes
the number. Calc32 had them until 1.2; `test_core` now compares the two after every sequence of four keys.

The last two come from the limits of `double` rather than from a mistake in the code.

`2 - (- 3)`: "(" left 2 on the display, and the minus after it took this number. Calc32 gave 3 until 1.2.1.

## Unit conversion

| Unit | ReactOS | Calc32 |
|---|---|---|
| kilowatt hour | 3600 J | 3600000 J |
| square millimeter | 1000000 m² | 0.000001 m² |
| square shaku, to and from m² | two different sizes | (10/33)² m² |
| tsubo | 1.09 m² | 400/121 = 3.31 m² |
| to | 18040 l | 24010/1331 = 18.04 l |
| gou | 0.1809 l | 2401/13310 = 0.1804 l |
| baht (weight) | 12.244 g | 15 g |
| nutrition calorie | 4.182 J | 4184 J (1 kcal) |
| Thai va and the other lengths of its system | 2.032 m, 80 inches | 2 m, metric since 1923 |

Rounded or old values replaced by the exact ones: astronomical unit, parsec, electronvolt, BTU, psi, millimeter of mercury,
cubic foot and yard, US bushel, oil barrel, foot per hour, danbo, jeongbo.

Some names were wrong, too; those in `shared/languages` are correct. "Centimeters/hour" was a centimeter per second. In Russian the se
was called "хэйхо сяку", which is a square shaku, a unit 1080 times smaller; a "лошадиная сила" is metric, 735.5 W, while this one is
British, 745.7 W; and most Japanese and Korean measures were misspelled.

The currencies are left out. They were the ones replaced by the euro, at the official fixed rates, two of them written
wrongly (drachma, lats). `test_units` compares every unit, under the name that the user reads, with its definition; the original table is kept in
`tests/reactos-engine` for the recording.

Setting `calc_fixes = 0` brings back the original behaviour of the button logic; `test_golden` runs this way.
