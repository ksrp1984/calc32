**New: reverse Polish notation.** `View -> Scientific RPN` is the scientific mode as in the calculators of HP: `2 Enter 3 +` instead of `2 + 3 =`.

* A stack of four numbers: T, Z and Y are always in sight above the display. `Enter`, `Swap` and `Drop` stand in the place of `=` and the parentheses.
* `%` leaves the number that it was taken of: `200 Enter 10 %` is 20, and `+` then gives 220.
* An error changes nothing in the stack, and CE takes it away.
* The history keeps final results: `(2 + 3) * (4 - 5)` is one line there, `2 3 + 4 5 - *`, not three.
* Hex, Oct, Bin, the bits of the number, constants, the memory and statistics work there, too.
* 3,000 random sequences of keys give the same stack as [Free42](https://thomasokken.com/free42/).

**Also changed since 1.5.3:**

* Windows: the place of the window is remembered when it is closed minimized, and the place and the mode when Windows shuts down.
* Windows: the right button works on the line above the number, too.
* A typed number above 9.99e+9999, which is too large: `C` takes it away at once, `MS` and `Dat` do not use it as a 0.
* Linux: a man page.

**Installation**

* Windows 10 (version 1607 or later) / 11, 64-bit: download `calc32.exe` below and start it. The file is not signed, so Windows may ask before the first start.
* Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

      sudo apt install ./calc32_*_amd64.deb
