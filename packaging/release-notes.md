**New: Calc32 for Windows.** One file, `calc32.exe`, made with nothing but the Windows API. It has the same modes, themes, languages, history
and bits as the version for Linux, and the same calculation.

Microsoft Defender may take `calc32.exe` for something bad and show a name that ends with `!ml`, such as `Wacatac.B!ml`. That is a guess of a trained model
about a new file without a signature, not a known virus. The file is built by GitHub from this source, and its SHA-256 is in the list below.

**Changed since 1.5:**

* Windows: a new scale is shown at once, the number and the history stay. The settings are in `%APPDATA%\calc32\calc32.ini`.
* Hex, Dec, Degrees, Inv and the others stand in the middle of their frames, not at the left side.
* Modern light and Modern dark: the memory buttons can be told from the window, and there is a line between the expression and the number.

**For those who build it themselves:** the themes have moved to `shared/themes`; both versions use the same files.
See [development.md](https://github.com/ksrp1984/calc32/blob/main/docs/development.md).

**Installation**

* Windows 10 (version 1607 or later) / 11, 64-bit: download `calc32.exe` below and start it. The file is not signed, so Windows may ask before the first start.
* Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

      sudo apt install ./calc32_*_amd64.deb
