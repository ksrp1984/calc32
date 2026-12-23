The first release of Calc32, a classic Windows XP-style calculator for Linux.

* Standard and scientific modes, Hex / Oct / Bin, statistics, unit conversion
* 32-digit precision: `0.1 + 0.2 - 0.3` is exactly 0
* Light, dark and classic themes
* English and Russian interface

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb

If you installed Calc32 from source before, remove that version first:
`sudo cmake --build build --target uninstall`.
