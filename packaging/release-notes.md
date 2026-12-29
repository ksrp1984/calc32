**New: Calc32 for Windows.** One file, `calc32.exe`, made with nothing but the Windows API. It has the same modes, themes, languages, history
and bits as the version for Linux, and the same calculation.

`calc32.exe` was in 1.5.1 for a short time only, because Microsoft Defender took a copy of it for a virus on one computer. Here it also says who made it and
that it needs no administrator rights. It is built by GitHub from this source; the SHA-256 of the file is next to it in the list below.

**Changed since 1.5:**

* Hex, Dec, Degrees, Inv and the others stand in the middle of their frames, not at the left side.
* Modern light and Modern dark: the memory buttons can be told from the window, and there is a line between the expression and the number.

**For those who build it themselves:** the themes have moved to `shared/themes`; both versions use the same files.
See [development.md](https://github.com/ksrp1984/calc32/blob/main/docs/development.md).

**Installation**

* Windows 10 / 11 (64-bit): download `calc32.exe` below and start it. The file is not signed, so Windows may ask before the first start.
* Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

      sudo apt install ./calc32_*_amd64.deb
