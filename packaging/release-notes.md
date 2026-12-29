**New:**

* Two flat themes in the manner of newer Windows calculators: Modern light and Modern dark (`Options -> Theme`). The buttons are where they were.
* French interface. It is chosen by itself if the system is French; corrections by native speakers are welcome.
* The digits A to F can be typed on a Russian keyboard in Hex, without switching the layout.
* Unit conversion: metric horsepower (735.5 W), next to the British one.

**Changed:**

* The history is closer to the buttons, by the same distance in all modes.
* The themes and the languages in the menu are in another order: light first, then by name of the file; languages by their names.

**For those who build it themselves:** a language is one text file in `shared/languages`, a theme is one style sheet in `frontends/qt/themes`.
Put a file there, build, and it is in the menu. See [development.md](https://github.com/ksrp1984/calc32/blob/main/docs/development.md#a-new-language).

The calculation is now checked against about 6500 examples recorded from the calculator of Windows XP, twice as many as before: F-E, dms,
radians, grads and statistics give the same result to the last digit.

**Installation** on Debian 12 / 13 and Ubuntu 24.04 (amd64): download the `.deb` below and run

    sudo apt install ./calc32_*_amd64.deb
