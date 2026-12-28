**The bits of the number:** `Options -> Bits of the number` or Ctrl+B shows 64 cells below the display. A click flips a bit, and
the number changes; a fraction is dropped. After an operator this makes the second number: 5, +, a click on bit 1, = is 5 + 7.

In Hex, Oct and Bin only the bits of the chosen size can be pressed. A negative number is shown in two's complement. The bits
work in every mode; they are off by default, and the window then looks as before.

**Wrong results corrected:**

* A result shown as a whole number could be a little less inside, and what depends on the whole part went wrong: `100 log Int`
  gave 1, `1000 log Hex` gave 2, `0.5 Inv sin dms` gave 29.596 instead of 30. The same with n!, Mod, And, Or, Xor, Not, Lsh,
  and after long chains of multiplications and divisions. Now everything goes on with the number shown.
* Powers of negative numbers with a fraction that can be reduced: `(-2)^(6/2)` gave 8, `(-32)^0.2` gave 2. Now -8 and -2.
* And, Or, Xor and Not in Dec with numbers from 2^63 on: `18446744073709551615 Or 0` gave -1.
* Hex, Oct, Bin: when a smaller size was chosen after an operator and then the operator was replaced, the display showed more
  digits than the size allows.
* After `=` and another number base `(` multiplied the old result: `FF + 1 =`, Dec, `(2 + 3) * 4 =` gave 5120, now 20.
* F-E dropped a digit of a long number for every zero after the point: 1 / (3 * 10^40) was shown as `0.e-41`.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
