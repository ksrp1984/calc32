// Themes. The colour of a button label is given not directly but as a role
// ("red", "blue", "purple"), so that each theme can pick a readable shade.
#pragma once
#include <QString>

enum class Theme { Light, Dark, Classic };

void    applyTheme(Theme theme);
Theme   currentTheme();
QString themeKey(Theme theme);                  // name used in the settings file
Theme   themeFromKey(const QString &key);       // unknown name -> Light
QString themeTitle(Theme theme, bool russian);
QString buttonRole(int rgb);                    // ReactOS colour -> role
