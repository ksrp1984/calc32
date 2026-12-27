**New: a line above the number shows all that has been typed.** `Options -> Expression line` or Ctrl+E.

* `((2 + 3) + 4) * 2` stays in sight while you type; after `=` it remains above the result.
* The end of a long expression is shown, the tool tip has all of it.
* The line is off by default and the window then looks as before. The choice is saved.

The history now keeps parentheses the way they were typed.

**Wrong results corrected.**

* `5 + 2`, Back, `=` gave 10: when Back had deleted all digits, the display showed 0, but the number before it went on.
  In the F-E notation CE did the same.
* After an error some buttons went on calculating instead of waiting for C or CE: `1 / 0 =`, Radians, `+ 5 =` gave 5,
  and `5 + 0 ln`, Hex, `3 =` gave 8.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
