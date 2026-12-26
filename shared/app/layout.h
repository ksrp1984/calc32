// Pages, menus and texts of the calculator, made from the ReactOS resources
#pragma once
#include "window.h"

namespace calc32 {

enum { IDM_THEME_FIRST = 9000, IDM_LANGUAGE_FIRST = 9100 };         // menu items that ReactOS does not have

Page mainPage(int layout, bool russian);
Page statisticsPage(bool russian);
std::vector<Menu> menuBar(int layout, bool decimal, bool russian);
std::string resourceText(int ids, bool russian);                    // IDS_*
std::string aboutText(bool russian);                                // %1 is replaced with the name of the window library

} // namespace calc32
