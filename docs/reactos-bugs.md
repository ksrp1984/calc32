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
| Hex: `2 x^y 3 =` | crash | 8 |
| `5 Mod`, switch to standard mode, `3 %` | crash | Error |
| `2 Sqrt`, `x^2` | 2.00000000000001 | 2 |
| `0.1 + 0.2 - 0.3 =` | 5.55e-17 | 0 |

The first three after the sine have one cause: an operator pressed after `)`, `MR` or a lone `0` discards the pending operation.
Calc32 1.0 had this bug too; it was found by comparing with the Windows XP calculator and fixed in 1.0.1.

The last two come from the limits of `double` rather than from a mistake in the code.

Setting `calc_fixes = 0` brings back the original behaviour of the button logic; `test_golden` runs this way.
