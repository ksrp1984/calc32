# Calc32 development

## Layout

| Directory | Contents |
|---|---|
| `core/` | Button logic: `winmain.c` from ReactOS without the window; the order of operations follows Windows XP |
| `engine/` | Calculations: the operator stack from ReactOS, numbers by Ratpack |
| `third_party/ratpack/` | Exact arithmetic of the Windows calculator (Microsoft, MIT), unmodified |
| `compat/` | Win32 types; locale-independent printf/scanf |
| `ui/` | The Qt window; `resources.inc` is generated from the ReactOS `lang/*.rc` files |
| `tests/`, `tools/` | Tests; `tests/reactos-engine/` holds the original `double` engine for comparison |

Numbers are stored as fractions with 32-digit precision, up to 9.99e+9999. `1/3*3` is exactly 1.

The wrapper `engine/number.cpp` works around weak spots of Ratpack: logarithms and fractional powers of huge numbers
(`ln 1e9999` returned 0), the sign of `arctan` of huge numbers, and hanging on `sin 1e9999`
(arguments above 1e100 give "Error").

## Themes

`View -> Theme`: Light (default), Dark, Classic. The choice is saved. Colours are in the `themes[]` table in
`ui/theme.cpp`; a new theme is one more row there plus a value in `enum class Theme`.
The title bar is drawn by the window manager and is not affected.

## Tests

    cd build && ctest --output-on-failure

* `test_core` - known answers, comparison with libm, 100,000 random key presses for stability
* `test_precision` - functions checked to the 30th digit against MPFR (built only if `libmpfr-dev` is installed)
* `test_engines` - 6,000 random sessions: Ratpack against the original ReactOS engine, within `double` precision
* `test_golden` - 2,500 recorded sessions of the original ReactOS Calc (`golden.txt`), compared after every key press.
  Checks the button logic together with the original engine. Sessions where the original crashed or printed NaN
  are left out; numbers may differ by 2e-14 because of different libm versions
* `test_xp` - about 3,000 recorded sessions of the Windows XP `calc.exe` (`xp.txt`), see [xp-comparison.md](xp-comparison.md)
* `test_install` - installing and uninstalling with umask 022, 027 and 077
* `test_ui` - mouse, keyboard, menus, clipboard, statistics, themes, languages, layout (no display needed)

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
