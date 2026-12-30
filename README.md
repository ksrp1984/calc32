**English** | [Русский](README.ru.md)

# Calc32

A classic Windows XP-style calculator for Linux (Qt) and Windows (one file, nothing but the Windows API).

<img src="docs/light.png" width="810" alt="Light theme: standard and scientific modes, as in Windows XP">

<img src="docs/dark.png" width="810" alt="Dark theme: scientific mode with the expression line, the history and the bits of the number">

<img src="docs/modern.png" width="810" alt="The modern themes: light, standard mode, and dark, scientific mode">

<img src="docs/rpn.png" width="810" alt="Reverse Polish notation: the stack above the number, the history on the right">

## Features

* Standard and scientific modes, Hex / Oct / Bin, statistics, unit conversion
* Reverse Polish notation (RPN) with a stack of four numbers, as in the calculators of HP: `2 Enter 3 +` (`View -> Scientific RPN`)
* 32-digit precision: `0.1 + 0.2 - 0.3` is exactly 0, `1 / 3 * 3` is exactly 1. Numbers up to almost 10^10000
* Light, dark, classic and two flat modern themes (`Options -> Theme`), each in [a style sheet of its own](docs/development.md#themes)
* Constants in a menu: speed of light (c), Planck constant (h) and others, CODATA 2022, SI units (scientific mode)
* A line above the number shows all that has been typed, such as `((2 + 3) + 4) * 2` (`Options -> Expression line`, Ctrl+E)
* History of calculations in a panel on the right (`Options -> History`, Ctrl+H); a double click brings a result back,
  Ctrl+C or the right button copies it
* The 64 bits of the number below the display; a click flips one (`Options -> Bits of the number`, Ctrl+B)
* Scale from 100% to 200% (`Options -> Scale`), on top of the scale of the system
* Keyboard input; select and copy the whole number or any part of it
* English, French and Russian interface, following the system or chosen in `Options -> Language`; [one file](docs/development.md#a-new-language) adds another one
* The digits A to F can also be typed on a Russian keyboard

## Installation

**Windows** 10 (version 1607 or later) / 11, 64-bit: download `calc32.exe` from [Releases](https://github.com/ksrp1984/calc32/releases) and start it; there is
nothing to install. The file is not signed, so Windows may ask before the first start. The settings are kept in `%APPDATA%\calc32\calc32.ini`.

**Package** for Debian 12 / 13 and Ubuntu 24.04 (amd64), any desktop: download the `.deb` from
[Releases](https://github.com/ksrp1984/calc32/releases) and run

    sudo apt install ./calc32_*_amd64.deb

To remove it: `sudo apt remove calc32`.

**From source** on Debian or Ubuntu:

    sudo apt install cmake g++ qt6-base-dev
    cmake -S . -B build && cmake --build build -j
    sudo cmake --install build                       # for all users, into /usr/local

For the current user only, without sudo: `cmake --install build --prefix ~/.local`.
To try it without installing: `./build/calc32`. Qt 5 (`qtbase5-dev`) is used if there is no Qt 6; on Wayland its menus do not follow the mouse at a scale other than 100%.

On Windows the same two commands build `calc32.exe`: see [development.md](docs/development.md#the-windows-frontend).

To uninstall: `sudo cmake --build build --target uninstall` (keep the `build` directory, it holds the list of installed files).

## Differences from the Windows XP calculator

* `2 + 2 * 2 =` in standard mode gives 6 (operator precedence). XP calculated from left to right: 8.
* `200 * 10 % =` gives 20. In XP `%` also shows 20, but `=` then multiplies once more: 4000.
* `(2) (3) =` gives 6: "(" after a number multiplies. XP dropped the first number: 3.
* Cube roots of negative numbers work; XP shows an error.

Everything else is checked against the real XP `calc.exe` on about 6500 examples: see [the comparison](docs/xp-comparison.md).

## Development

The project layout, tests and comparison with the original are described in [docs/development.md](docs/development.md).

## Origins

Calc32 started as a port of the [ReactOS](https://reactos.org) calculator. The button logic, window layout,
interface texts and unit conversion tables come from it. ReactOS Calc was written by Carlo Bramini.
The [bugs found in it](docs/reactos-bugs.md) are fixed here.

Calculations are done by [Ratpack](https://github.com/microsoft/calculator), the exact arithmetic library
of the Windows calculator, open-sourced by Microsoft.

Everything else - the Qt and the Windows window, themes, the wrapper around Ratpack, tests, icon and installation, as well as
the porting of the ReactOS code itself - was written by Claude (an AI model made by Anthropic) following the requests
and feedback of the project owner, who set the tasks, tried the program on his own system and found bugs.

This project is not affiliated with or endorsed by Microsoft, ReactOS or Anthropic. Windows is a trademark of Microsoft.

## License

GNU LGPL 2.1 or later, see [LICENSE](LICENSE).

* ReactOS Calc: © 2007-2017 Carlo Bramini, LGPL 2.1 or later (according to the file headers). Taken from ReactOS commit
  `2f40c31e5e7cbee91ebfa69e0c4394455198c664`; the `copying.txt` (GPL 2) found next to it is kept as `tests/reactos-engine/COPYING`.
* Ratpack: © Microsoft Corporation, [MIT](third_party/ratpack/LICENSE).
* Catch2 (tests only): © Catch2 Authors, [BSL-1.0](third_party/catch2/LICENSE.txt).
