**New: history of calculations.** `Options -> History` or Ctrl+H opens a panel on the right of the window.

* The expression is in small letters, the result below it in large ones; the newest is at the top.
* A double click brings the result back to the display with all its digits.
* The broom in the menu bar clears the list.
* The panel is closed by default, the choice is saved. The last 100 calculations are kept until the program is closed;
  nothing is written to disk.

**Unit conversion: wrong units corrected.**

* Kilowatt hour (1000 times too small), square millimeter, to, tsubo, square shaku, gou, baht, nutrition calorie, Thai lengths.
* Astronomical unit, parsec, electronvolt, BTU, psi, cubic foot and others now have their exact values instead of rounded ones.
* Currencies are removed: they were only those replaced by the euro, and a calculator without internet cannot know rates.

Fixed: in Hex, Oct and Bin some results that need more than 64 bits were shown as 0 instead of an error.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
