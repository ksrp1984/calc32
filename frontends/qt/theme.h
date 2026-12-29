// The themes: the files of frontends/qt/themes. What they can set is in docs/development.md
#pragma once
#include "window.h"
#include <QList>
#include <QPalette>
#include <QString>

struct Theme {
    QString key, name;                          // "dark" from dark.qss, "Dark"
    QString style;                              // of Qt; draws everything that the style sheet does not
    QPalette palette;
    QString css;                                // the whole file: Qt passes over the block "Theme"
};
const QList<Theme> &themes();                   // "light", then the others by key
void applyTheme(const QString &key);

// After the desktop has got other colours, fonts or another style: KDE gives them to the programs that are running. The key of the theme
// that must be applied again, or an empty one
QString lostTheme();

const char *roleName(calc32::Role role);        // the "role" property of a button, used by the style sheets
