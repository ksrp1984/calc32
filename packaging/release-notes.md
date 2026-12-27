**New: constants.** The menu `Constants` in the scientific mode puts them on the display, the expression shows the symbol: `2 * c`.

* Mathematics, electromagnetism, elementary particles, thermodynamics, gravitation: speed of light (c), Planck constant (h) and others.
* SI units, the values of CODATA 2022. As the `pi` button, they work in Dec only.

**Wrong results corrected.**

* `2 - (- 3) =` gave 3 instead of 5: the minus after "(" took the number that was still on the display, so it was `2 - (2 - 3)`.
  "(" after an operator now begins with 0, as in the calculator of Windows.
* `(2) (3) =` gave 3 instead of 6: "(" after a number, a function or ")" now multiplies, `2 + 5 (3) =` is 17.
* `7 MS`, `2 +`, Inv, `MS`, `* 3 =` gave 6 instead of 23: the number exchanged with the memory was not used.

The expression line and the history show a sign the way it was typed: `2 - (-3)`, `-3 + 5`.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
