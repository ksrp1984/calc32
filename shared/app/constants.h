// The Constants menu
#pragma once

namespace calc32 {

struct Constant {
    const char *name;                                       // key of shared/languages
    const char *symbol;                                     // nullptr: the title of a submenu, its constants follow
    const char *value;                                      // nullptr: pi
};
extern const Constant constants[];
extern const int constantCount;

} // namespace calc32
