Corrections only. Everything that can be typed, pasted or clicked was checked against the rules of the Windows calculator and
against independent models, and what was found is corrected.

**Wrong numbers:**

* After a one-digit result a new number lost its first digit if it was the same one: `9 sqrt`, then `35` was 5. Also in Hex, Oct and Bin.
* The exponent: `1 Exp +/- 5` gave 1e+5 instead of 1e-5, and a fifth digit changed the first four.
* Pasting: `1.6e+60` copied from the calculator itself became 1.6 + 60; `7 *` and a pasted `-5`; `1,234.5` where the comma separates
  thousands. A number may now have more digits than one can type. A log or a book pasted by mistake no longer stops the program for minutes.
* Copying with F-E after CE lost the last digit of the exponent.
* `)` without `(`, or Exp after an operator, changed the calculation: `5 + ) - 3 =` gave 7.
* Factorials in Hex, Oct and Bin from 28h on gave an error; results of nearly 1e-9999 became 0.
* The memory lost the fraction when the number base was changed, also by M+ in Hex, Oct and Bin.

**The window:**

* When a mode, a panel or the language was switched, the window disappeared for a moment and could come back at another place. Now it
  stays where it is.
* Under X11 it was a title bar higher at every start. It could not be seen if it was closed on a screen that is not there any more.
* Fonts of the desktop larger than 10 points cut off "8 bytes", "Gradians" and other texts (KDE; GNOME with Qt 6.5 or newer).
* When KDE got another colour scheme while the calculator was running, a part of the texts could not be read until the next start.
* Unit conversion: after a unit was chosen with the mouse, the typed digits were lost.
* Every change of the number base left a quarter of a megabyte in the memory.
* At 110% the edges of the field with the expression line and of the history were not complete. The buttons of the message windows have
  room around the text.
* As in Windows XP: MC, Deg, Rad, Grad, Inv and Hyp end the typing of a number, `M` disappears when the memory becomes 0, digits are grouped also in
  a number with an exponent.
* The list of the statistics follows F-E.
* Names of units: "Centimeters/hour" was a centimeter per second. In Russian "лошадиная сила" is now marked as British (745.7 W, the
  usual one has 735.5), and the Japanese and Korean measures have their usual names.
* English menus: two pairs of items in View had the same access key, and "About ReactOS Calc" is "About Calc32".

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
