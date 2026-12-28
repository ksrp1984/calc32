# Calc32 development

## Layout

| Directory | Contents |
|---|---|
| `shared/core/` | Button logic: `winmain.c` from ReactOS without the window; the order of operations follows Windows XP |
| `shared/engine/` | Calculations: the operator stack from ReactOS, numbers by Ratpack |
| `third_party/ratpack/` | Exact arithmetic of the Windows calculator (Microsoft, MIT), unmodified |
| `third_party/catch2/` | Test library, 3.16.1 (BSL-1.0), unmodified; not part of the program |
| `shared/app/` | Behaviour of the window without a window library; `resources.inc` is generated from the ReactOS `lang/*.rc` files |
| `frontends/qt/` | The Qt frontend: draws what `shared/app` tells it and reports what the user does |
| `tests/`, `tools/` | Tests; `tests/reactos-engine/` holds the original `double` engine for comparison, with a stand-in for `windows.h` |

Everything in `shared/` uses only standard C and C++: no operating system, no window library, no compiler extensions.
CI runs its tests on Linux (GCC), Windows (MSVC) and macOS (Clang, ARM).

## The window and its frontend

`shared/app/window.h` contains only interfaces:

| Interface | Implemented by | Purpose |
|---|---|---|
| `Window` | the frontend | show a page, a menu, the state of the controls |
| `Clipboard`, `Settings` | the frontend | text of the clipboard, saved settings |
| `Events` | `App` | a button, a key, a menu item, a closed window |

`App` decides what every button, key and menu item does and what is shown afterwards; `Units` keeps the lists of the unit
conversion; `layout.cpp` makes pages and menus from the ReactOS resources. A frontend contains no such decisions.
`frontends/qt/main.cpp` connects the parts. The calculation in `shared/core/` is global, so there is one calculator per process.

Numbers are stored as fractions with 32-digit precision, up to 9.99e+9999. `1/3*3` is exactly 1. Functions have to round:
`log 1000` is 2.999...9 inside, while the display shows 3. A number that differs from the one shown only by such an error
becomes the one shown (`Rat::settle()`); without this Int gave 2, and `0.5 Inv sin dms` 29.596 instead of 30.

The wrapper `shared/engine/number.cpp` works around weak spots of Ratpack: logarithms and fractional powers of huge numbers
(`ln 1e9999` returned 0), the sign of `arctan` of huge numbers and of `(-2)^(6/2)`, and hanging on `sin 1e9999`
(arguments above 1e100 give "Error").

## Themes

`Options -> Theme`: Light (default), Dark, Classic. The choice is saved. Colours are in the `themes[]` table in
`shared/app/themes.cpp`, the look of the buttons in Qt is in `frontends/qt/theme.cpp`; a new theme is one more row in each and a title.

`Options -> Scale`: the values are in `scales[]` in `shared/app/layout.h`. `main.cpp` puts the saved one into `QT_SCALE_FACTOR`;
Qt reads it only at start, hence the restart.
The title bar is drawn by the window manager and is not affected.

## Constants

The `Constants` menu of the scientific mode is the table in `shared/app/constants.cpp`: a new constant is one more row. The
expression shows its symbol. `test_app` checks the values against each other, e.g. R = k * Nₐ.

## History, expression line, bits

`Options -> History` or Ctrl+H, `Options -> Expression line` or Ctrl+E, `Options -> Bits of the number` or Ctrl+B; without them
the window looks like the original. Whether they are shown is saved, nothing else is written to disk.

`shared/core/calc_core.cpp` keeps the text every value came from next to the value; the calculation does not depend on it.
An operand entered before a change of the number base is marked with the old one: `10[dec] + A`.

* History: `=` adds an entry, the last 100 are kept until the program is closed, also while the panel is hidden.
* Expression line: `core_expression()` joins the texts of the pending operations and of the number on the display. After `=`
  or an error the text stays until the next number. The 0 that a sign at the beginning is subtracted from is left out:
  `(-3)`, unless it was typed.
* Bits: `core_bits()` tells what Bin would show, `core_press(IDC_BIT_FIRST + n)` flips a bit. The new number takes the place of
  the one on the display as if it was typed: without the fraction, after an operator it is the second number, after `=` a new
  calculation begins. In Dec a negative number stays negative while its highest bit is 1; any other number has no sign, as when
  Hex is switched to Dec. A number that does not fit into 64 bits has none.

## Tests

    cd build && ctest --output-on-failure

The tests of the calculations and of the behaviour use [Catch2](https://github.com/catchorg/Catch2) and do not need Qt. Only `test_ui`, which
checks the Qt window, uses QtTest. Without Qt installed:

    cmake -S . -B build -DBUILD_GUI=OFF && cmake --build build -j && ctest --test-dir build --output-on-failure

One line of a table can be run by its name: `./test_core "known answers" -c "10 + 0 / 7 ="`.

* `test_core` - known answers, comparison with libm, 100,000 random key presses for stability; after every sequence of
  four keys the number on the display must be the one that goes on
* `test_logic` - random calculations against an independent model of the buttons, compared after every key: parentheses,
  repeated `=`, going on with the result, functions, memory, percent, Hex / Oct / Bin. Every entry of the history is calculated
  again from its text, and the expression line after every key. `test_engines` and `test_golden` compare engines that share the
  button logic and cannot see a mistake in it
* `test_units` - the size of every unit of the conversion mode against its definition
* `test_precision` - functions checked to the 30th digit against MPFR (built only if `libmpfr-dev` is installed)
* `test_engines` - 6,000 random sessions: Ratpack against the original ReactOS engine, within `double` precision
* `test_golden` - 2,500 recorded sessions of the original ReactOS Calc (`golden.txt`), compared after every key press.
  Checks the button logic together with the original engine. Sessions where the original crashed or printed NaN
  are left out; numbers may differ by 2e-14 because of different libm versions
* `test_xp` - about 3,000 recorded sessions of the Windows XP `calc.exe` (`xp.txt`), see [xp-comparison.md](xp-comparison.md)
* `test_app` - behaviour of the window with a fake window, clipboard and settings: keyboard, menus, clipboard, statistics,
  unit conversion, themes, scales, languages, saved settings, overlapping controls
* `test_install` - installing and uninstalling with umask 022, 027 and 077
* `test_ui` - the same through the real Qt window: mouse, selection, fonts, colours, cut off texts (no display needed)

Memory checks: `cmake -S . -B build-asan -DSANITIZE=ON`.
Window screenshots: `mkdir -p shots; SCREENSHOTS=$PWD/shots QT_QPA_PLATFORM=offscreen ./test_ui`.
Live comparison with the original under Wine: see `tools/build-oracle.sh`.

## Installed directories

`install-dirs.cmake` creates directories with mode 755 whatever the umask is: an unreadable
`/usr/local/share/applications` can cause 100% CPU load in KDE Plasma. `uninstall.cmake` also removes directories left empty.

## Debian package

    cd build && cpack

The package works with the same or a newer Qt than it was built with, so GitHub Actions (`.github/workflows/build.yml`) builds it
on Debian 12, then installs, starts and removes it on Debian 12, Debian 13 and Ubuntu 24.04.
Pushing a tag such as `v1.0` creates a draft release with the package and the text of `packaging/release-notes.md`. The version comes from `project()` in `CMakeLists.txt`.

## Documentation

`README.md` is the main version; update `README.ru.md` along with it. Files in `docs/` are kept in English only.
