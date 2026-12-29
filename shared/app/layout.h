// Pages, menus and texts of the calculator, made from the ReactOS resources
#pragma once
#include "language.h"
#include "window.h"

namespace calc32 {

// Menu items that ReactOS does not have
enum { IDM_THEME_FIRST = 9000, IDM_LANGUAGE_FIRST = 9100, IDM_SCALE_FIRST = 9200, IDM_CONSTANT_FIRST = 9400,
       IDM_HISTORY = 9300, IDC_LIST_HISTORY, IDC_BUTTON_CLEAR_HISTORY, IDM_EXPRESSION, IDM_BITS };

// Scale of the window in percent. The frontend applies the saved "scale" when the program starts
const int scales[] = { 100, 125, 150, 200 };
const int scaleCount = int(sizeof(scales) / sizeof(scales[0]));
int scaleFromKey(const std::string &key);                            // index into scales; unknown -> 0

// history: with the panel on the right; expression: with the line above the number; bits: with the bits of the number below it
Page mainPage(int layout, const Language &lang, bool history, bool expression, bool bits);
Page statisticsPage(const Language &lang);
std::vector<Menu> menuBar(int layout, bool decimal, const Language &lang, const std::vector<Theme> &themes);
std::string unitName(int ids, const Language &lang);                // IDS_* of a unit or a category in conv_table
std::string aboutText(const Language &lang, const std::string &toolkit);

} // namespace calc32
