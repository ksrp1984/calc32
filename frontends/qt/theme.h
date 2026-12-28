// Draws a theme with Qt: the palette, the font and the style of the buttons
#pragma once
#include "window.h"

void applyTheme(const calc32::Theme &theme);

// After the desktop has got other colours, fonts or another style: KDE gives them to the programs that are running. The theme that must
// be applied again, or nullptr
const calc32::Theme *lostTheme();

const char *roleName(calc32::Role role);        // the "role" property of a button, used by the style sheet
