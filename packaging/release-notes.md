**Fixes wrong results in versions 1.0.1 and 1.0.2. Please update.**

* `=` pressed after the outermost `)` repeated the last operation from inside the parentheses:
  `(2 + 3) =` gave 8 instead of 5. The same with a function after `)`: `(2 + 3) sin =`, and with a second `=` when
  the parenthesis was left open: `(2 + 3 = =`.
  Expressions that go on after the parentheses, such as `(2 + 3) * 4 =`, were right.
* Hex, Oct, Bin: `Not`, `x^2`, `x^3`, `n!` and `MR` did not cut the result to Dword, Word or Byte: `9 Not` in Dword gave
  FFFFFFFFFFFFFFF6 instead of FFFFFFF6.
* Hex, Oct, Bin: numbers from 8000000000000000 on were divided and shifted right as negative ones.
* Hex, Oct, Bin: a shift by 64 or more left the number as it was: `1 Lsh 40 =` gave 1 instead of 0.
* Hex, Oct, Bin: a digit that does not fit the chosen size is not accepted; in Byte it was possible to type 1FF.
* After an error `CE` did nothing; now it works as `C`. `MR` no longer hides the error.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
