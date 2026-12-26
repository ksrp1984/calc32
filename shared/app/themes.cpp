#include "themes.h"

namespace calc32 {

const Theme themes[] = {
    // key       window    base      text      disabled  highlight and its text  red       blue      purple
    { "light",   0xECE9D8, 0xFFFFFF, 0x000000, 0xA5A294, 0x2F65C0, 0xFFFFFF,     0xE00000, 0x0000E0, 0xC000C0 },
    { "dark",    0x24262B, 0x17181B, 0xE8E8E8, 0x6C7078, 0x3D7BD9, 0xFFFFFF,     0xFF8A80, 0x8AB8FF, 0xE3A1F5 },
    { "classic", 0xD4D0C8, 0xFFFFFF, 0x000000, 0x808080, 0x0A246A, 0xFFFFFF,     0xFF0000, 0x0000FF, 0xFF00FF },
};
const int themeCount = int(sizeof(themes) / sizeof(themes[0]));

static const char *const titles[][2] = { { "Light", "Светлая" }, { "Dark", "Тёмная" }, { "Classic", "Классическая" } };
static_assert(sizeof(titles) / sizeof(titles[0]) == sizeof(themes) / sizeof(themes[0]), "every theme needs a title");

int themeFromKey(const std::string &key)
{
    for (int i = 0; i < themeCount; i++)
        if (key == themes[i].key) return i;
    return 0;
}

const char *themeTitle(int theme, bool russian) { return titles[theme][russian]; }

} // namespace calc32
