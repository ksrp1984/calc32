// Colours of the themes. How a button is drawn is up to the frontend.
#pragma once
#include "window.h"

namespace calc32 {

extern const Theme themes[];
extern const int themeCount;
int themeFromKey(const std::string &key);               // unknown name -> 0, the light theme
const char *themeTitle(int theme, bool russian);

} // namespace calc32
