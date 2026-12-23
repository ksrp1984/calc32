**Fixes wrong results in version 1.0. Please update.**

* An operator pressed after `)`, `MR` or a lone `0` could discard the pending operation:
  `(1 + 2) + (3 + 4) + (5 * 6)` gave 30 instead of 40, `10 + 0 / 7` gave 0 instead of 10.
  The bug came from the ReactOS calculator.
* The behaviour is now checked against the real Windows XP calculator on about 3000 examples and brought closer to it:
  percent with + and -, all 32 digits of small numbers, `+/-` in Hex, unsigned numbers when
  switching from Hex to Dec, priority of Or / Xor / Lsh, `MR` with empty memory

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
