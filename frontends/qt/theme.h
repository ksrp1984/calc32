// Draws a theme with Qt: the palette, the font and the style of the buttons
#pragma once
#include "window.h"

void applyTheme(const calc32::Theme &theme);
const char *roleName(calc32::Role role);        // the "role" property of a button, used by the style sheet
