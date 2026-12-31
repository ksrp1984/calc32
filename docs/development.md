# Calc32 development

## Layout

| Directory | Contents |
|---|---|
| `shared/core/` | `calc_core.cpp`: button logic, `winmain.c` from ReactOS without the window. `operations.cpp`: the order of operations, as in Windows XP. `stack.cpp`: the same for reverse Polish notation |
| `shared/engine/` | Calculations: the operator stack from ReactOS, numbers by Ratpack |
| `third_party/ratpack/` | Exact arithmetic of the Windows calculator (Microsoft, MIT), unmodified |
| `third_party/catch2/` | Test library, 3.16.1 (BSL-1.0), unmodified; not part of the program |
| `shared/app/` | Behaviour of the window without a window library; `resources.inc` has the pages of ReactOS Calc |
| `shared/languages/` | The languages of the interface, one file each |
| `shared/themes/` | The themes, one style sheet each, for all frontends |
| `frontends/qt/` | The Qt frontend: draws what `shared/app` tells it and reports what the user does |
| `frontends/winapi/` | The same for Windows, with nothing but the Windows API: one `calc32.exe`, no Qt |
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
conversion; `layout.cpp` makes pages and menus from the ReactOS resources and the texts of `Language`. A frontend contains no such decisions.
`frontends/qt/main.cpp` connects the parts. The calculation in `shared/core/` is global, so there is one calculator per process.

Numbers are stored as fractions with 32-digit precision, up to 9.99e+9999. `1/3*3` is exactly 1. Functions have to round:
`log 1000` is 2.999...9 inside, while the display shows 3. A number that differs from the one shown only by such an error
becomes the one shown (`Rat::settle()`); without this Int gave 2, and `0.5 Inv sin dms` 29.596 instead of 30.

The wrapper `shared/engine/number.cpp` works around weak spots of Ratpack: logarithms and fractional powers of huge numbers
(`ln 1e9999` returned 0), the sign of `arctan` of huge numbers and of `(-2)^(6/2)`, and hanging on `sin 1e9999`
(arguments above 1e100 give "Error").

## The Windows frontend

It is built on Windows by default (`-DFRONTEND=qt` chooses Qt there):

    cmake -S . -B build
    cmake --build build --config Release

| File | Contents |
|---|---|
| `mainwindow.cpp` | The windows, controls, menus and keys: implements `Window` |
| `draw.cpp` | How everything looks |
| `history.cpp` | The panel of the history |
| `system.cpp` | Clipboard, settings (`%APPDATA%\calc32\calc32.ini`), what the system prefers |

Buttons, the display and the lists are controls of Windows; it lets the program draw them (`WM_DRAWITEM`). The title bar and the height of the menu bar
belong to the system. `tests/test_winapi.cpp` sends the window the same messages as Windows does. It also runs under Wine.

## Themes

`Options -> Theme`: Light (default), Classic, Dark, Modern dark, Modern light. The choice is saved. `shared/app` knows no colours: `Window::themes()` tells which themes a
frontend has, and every button has a `Role`, the group it belongs to.

A theme is a file, `shared/themes/*.qss`. Every file there becomes a part of the program and an item of the menu, in every frontend.
Qt understands these files by itself. For the Windows API `shared/app/stylesheet.cpp` reads them and answers one question: how does this
part look in this state? Only `frontends/winapi/draw.cpp` asks it; the rest of that frontend knows no colours.

* It begins with the block `Theme`: the title, the Qt style, and the colours for everything that Qt paints by itself, such as menus and lists.
  Qt passes over this block; `theme.cpp` reads it. The rules can use these colours: `palette(window)`, `palette(base)`, `palette(text)`,
  `palette(highlight)`, `palette(highlighted-text)`, `palette(link)`.
* The rest is a [Qt style sheet](https://doc.qt.io/qt-6/stylesheet-syntax.html). `QPushButton` is for all buttons, a group changes what is
  different: `QPushButton[role="digit"]`. If a button has neither a background nor a border of its own, the Qt style draws it. Of two rules that
  are equally exact the later one counts, so `QPushButton:disabled` comes after the groups.
* A theme sets colours, gradients, borders and round corners. `font-weight` is allowed, too. Sizes, margins and fonts are the same in all themes; the tests refuse them in a theme.

| Role | Buttons |
|---|---|
| `digit` | 0 to 9, A to F, the decimal point, +/- |
| `operator` | + - * / Mod And Or Xor Not Lsh Int |
| `equals` | = |
| `function` | sin, ln, Exp, F-E, the parentheses and the others of the scientific mode |
| `simple` | Sqrt, %, 1/x (in the scientific mode a `function`), pi |
| `memory` | MC MR MS M+ |
| `clear` | Back CE C |
| `statistics` | Sta Ave Sum s Dat |
| `bit` | the bits of the number; `:checked` is 1 |

`QLabel[role="bit-number"]` are the small numbers next to the bits, `#expression` is the line above the number, its border the thin line below it.
`QLabel[number="true"]` is the number itself, `QFrame[role="field"]` the field around it and the history, `QFrame[role="group"]` the frames around
Hex Dec Oct Bin and others, `QFrame[role="indicator"]` the small fields for M and the parentheses. `QComboBox` are the lists of the conversion mode.

The title in the menu is `theme.<name of the file>` in `shared/languages`; without one it is `name` of the file.

`Options -> Scale`: the values are in `scales[]` in `shared/app/layout.h`. In Qt `main.cpp` puts the saved one into `QT_SCALE_FACTOR`;
Qt reads it only at start, hence the restart. On Windows it multiplies the scale of the monitor and changes at once.
The title bar is drawn by the window manager and is not affected.

## Constants

The `Constants` menu of the scientific mode is the table in `shared/app/constants.cpp`: a new constant is one more row. The
expression shows its symbol. `test_app` checks the values against each other, e.g. R = k * Nₐ.

## History, expression line, bits

`Options -> History` or Ctrl+H, `Options -> Expression line` or Ctrl+E, `Options -> Bits of the number` or Ctrl+B; without them
the window looks like the original. Whether they are shown is saved, nothing else is written to disk.

`shared/core/` keeps the text every value came from next to the value; the calculation does not depend on it.
An operand entered before a change of the number base is marked with the old one: `10[dec] + A`.

* History: `=` adds an entry, the last 100 are kept until the program is closed, also while the panel is hidden.
* Expression line: `core_expression()` joins the texts of the pending operations and of the number on the display. After `=`
  or an error the text stays until the next number. The 0 that a sign at the beginning is subtracted from is left out:
  `(-3)`, unless it was typed.
* Bits: `core_bits()` tells what Bin would show, `core_press(IDC_BIT_FIRST + n)` flips a bit. The new number takes the place of
  the one on the display as if it was typed: without the fraction, after an operator it is the second number, after `=` a new
  calculation begins. In Dec a negative number stays negative while its highest bit is 1; any other number has no sign, as when
  Hex is switched to Dec. A number that does not fit into 64 bits has none.

## Reverse Polish notation

`View -> Scientific RPN` is the scientific page with `Enter`, `Swap` and `Drop` in place of `=` and the parentheses, and with `%`.
`Stack` (`shared/core/stack.h`) takes the place of `Operations`; typing, functions, memory and number bases are the same code.

* Four numbers as in an HP-42S: X is the display, `core_stack()` tells the three above it. What goes down leaves a copy at the top
  after an operator, and a 0 after `Drop`, as in Free42.
* `200 Enter 10 %` is 20, and 200 stays: `+` gives 220.
* An error changes nothing: CE brings the number back, with its base, too (there is no Hex number for `51 n!`), C clears everything.
* After `Dat` the next number takes the place of the one added, as after the key for data of an HP. So the data do not fill the stack.
* What is seen is what is calculated: a number of another base or a larger size is used as the stack shows it. Until then it keeps its
  value, so looking at the display in Hex does not cut the fractions above it.
* History: every operation makes an entry, and the entries of the results that it used go away. So final results stay: `2 3 + 4 5 - *`.
  An entry typed again gives the same result. That is why a percentage has its base in the text, `200 10 % 3 *`, and becomes a
  number of its own, 20, when the base is not below it any more (`expr_t::below`); and why numbers have no groups of digits there.
* There is no expression line here. The keys `(` and `)` are `Swap` and `Drop`, `%` is the percent and not `Mod`.
* The number stays when this mode is chosen or left; the stack and what was pending do not.

## Typing and pasting

As in Windows XP, whose rules can be read in the source of its successor
([CalcInput.cpp](https://github.com/microsoft/calculator/blob/main/src/CalcManager/CEngine/CalcInput.cpp), MIT):

* 32 digits, with the zeros after the point but without the one before it. The exponent has up to four; the sign can come before them.
* A key that cannot do anything leaves no trace: `5 + ) - 3` and `5 + Exp - 3` are `5 - 3`.
* A memory, angle or number base key, Inv and Hyp end the typing: `12 MC 3` is 3.

Pasting presses the keys of the text, but reads decimal numbers whole: `-1 234,5e-7` in any system, with more digits than can be typed. A
sign belongs to the number where a number is expected: `3*-2`. The sequences of XP work, too: `:c :e :m :p :q :r` and `\`.
A text that takes more than three seconds is not a calculation: "Error".

## The window on a desktop

What the tests, which have no desktop, only imitate:

* The window must not be without contents for a moment: Qt hides a window without a size, and the window manager then puts it at
  another place.
* The place that is saved is the one of the contents, not of the frame: under X11 there is no frame yet when the program starts.
* The letters are 11 pixels high. KDE, and since Qt 6.5 GNOME, give buttons and labels their own font, which is stronger; it may be
  as large as 13 pixels, because the places in the window have fixed sizes.
* KDE gives a new colour scheme, style or font to the programs that are running. Then the theme is applied again.
* At a scale such as 110% a child that fills its background is rounded up to a larger area and can cover the frame around it.

## Tests

    cd build && ctest --output-on-failure

The tests of the calculations and of the behaviour use [Catch2](https://github.com/catchorg/Catch2) and do not need Qt. Only `test_ui`, which
checks the Qt window, uses QtTest. Without Qt installed:

    cmake -S . -B build -DBUILD_GUI=OFF && cmake --build build -j && ctest --test-dir build --output-on-failure

One line of a table can be run by its name: `./test_core "known answers" -c "10 + 0 / 7 ="`.

* `test_core` - known answers, comparison with libm, 100,000 random key presses for stability; after every sequence of
  four keys the number on the display must be the one that goes on. Random sessions end in the same way whether a window reads
  everything after every key or not
* `test_input` - typing numbers against a model of the rules above, copying, pasting: every random text must do the same as its keys
* `test_operations` - the order of operations alone, without a display and keys
* `test_logic` - random calculations against an independent model of the buttons, compared after every key: parentheses,
  repeated `=`, going on with the result, functions, memory, percent, Hex / Oct / Bin. Every entry of the history is calculated
  again from its text, and the expression line after every key. In reverse Polish notation the numbers on the screen after every key
  must follow from those before it, in every base and size. `test_engines` and `test_golden` compare engines that share the
  button logic and cannot see a mistake in it
* `test_units` - the size of every unit of the conversion mode, under the name that the user reads, against its definition
* `test_precision` - functions checked to the 30th digit against MPFR (built only if `libmpfr-dev` is installed)
* `test_engines` - 6,000 random sessions: Ratpack against the original ReactOS engine, within `double` precision
* `test_golden` - 2,500 recorded sessions of the original ReactOS Calc (`golden.txt`), compared after every key press.
  Checks the button logic together with the original engine. Sessions where the original crashed or printed NaN
  are left out; numbers may differ by 2e-14 because of different libm versions
* `test_xp` - about 3,000 recorded sessions of the Windows XP `calc.exe` (`xp.txt`), see [xp-comparison.md](xp-comparison.md)
* `test_stack` - reverse Polish notation: 2,000 random sequences with the whole stack as Free42 3.5.7 leaves it (`free42.txt`), and
  1,500 examples of `xp.txt` put into the other order
* `test_rpn` - the same sequences typed on the keys of that mode, 1,000 more with functions, pi and the memory (`free42-functions.txt`),
  correcting, number bases, the history; whatever fails after random keys, CE brings everything back
* `test_app` - behaviour of the window with a fake window, clipboard and settings: every key in every mode, every button by what is
  written on it, all texts, colours and places, menus, clipboard, statistics, unit conversion, themes, scales, languages, saved
  settings, overlapping controls; a random user
* `test_install` - installing and uninstalling with umask 022, 027 and 077
* `test_ui` - the same through the real Qt window: every button, mouse, focus, selection, fonts, colours, cut off texts, objects left in
  the memory (no display needed). A random user again: the window must show what `shared/app` tells it. ctest runs it at 100%, 110% and 150%

Memory checks: `cmake -S . -B build-asan -DSANITIZE=ON`.
Window screenshots: `mkdir -p shots; SCREENSHOTS=$PWD/shots QT_QPA_PLATFORM=offscreen ./test_ui`.
Live comparison with the original under Wine: see `tools/build-oracle.sh`.

## A new language

1. Copy `shared/languages/en.txt` to a file with the code of the language: `de.txt`, or `pt_BR.txt` for one country. UTF-8.
2. Translate what is to the right of `=`. `language` is the name in the menu. `&` stands before the letter for Alt; no two items of a menu
   may have the same one. A line that is left out is shown in English.
3. If the keyboards of this language are not Latin, add the letters at the places of A to F, in capitals: `hex = Ф И С В У А`. They type these
   digits in Hex, whatever the language of the interface is.
4. Build. The language is in `Options -> Language`, and is chosen by itself if the system has it.
5. Run the tests. They go through all languages and report missing texts, access keys that are used twice, two units with the same name and texts that
   are too long for their place.

The names of the program in the menu of the desktop are in `res/calc32.desktop`.

## Installed directories

`install-dirs.cmake` creates directories with mode 755 whatever the umask is: an unreadable
`/usr/local/share/applications` can cause 100% CPU load in KDE Plasma. `uninstall.cmake` also removes directories left empty.

## Debian package

    cd build && cpack

The package works with the same or a newer Qt than it was built with, so GitHub Actions (`.github/workflows/build.yml`) builds it
on Debian 12, then installs, starts and removes it on Debian 12, Debian 13 and Ubuntu 24.04.
Pushing a tag such as `v1.0` creates a draft release with the package, `calc32.exe` and the text of `packaging/release-notes.md`. The version comes from `project()` in `CMakeLists.txt`.

The files in `debian/` are for Debian itself, where a package is built from the source with debhelper and with Catch2 of the system (`-DSYSTEM_CATCH2=ON`).
GitHub builds it in Debian testing for amd64, i386 and arm64, then runs `lintian` and `debian/tests/calculate`, which types a calculation
into the installed program. The same on any machine with Docker, for what is committed:

    docker run --rm -v "$PWD:/src:ro" debian:testing sh /src/debian/check.sh

## Documentation

`README.md` is the main version; update `README.ru.md` along with it. Files in `docs/` are kept in English only.
