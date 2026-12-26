**Fixes wrong results in versions 1.0.1 and 1.0.2. Please update.**

* `=` pressed after the outermost `)` repeated the last operation from inside the parentheses:
  `(2 + 3) =` gave 8 instead of 5. The same with a function after `)`: `(2 + 3) sin =`, and with a second `=` when
  the parenthesis was left open: `(2 + 3 = =`.
  Expressions that go on after the parentheses, such as `(2 + 3) * 4 =`, were right.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
