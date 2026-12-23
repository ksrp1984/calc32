#include "theme.h"
#include <QtWidgets>

namespace {
struct Colors {
    const char *key, *ru, *en, *style;
    QRgb window, base, text, disabled, highlight, highlightText;
    QRgb red, blue, purple;
    // button background; if empty, the Qt style draws it
    const char *button;
};

const Colors themes[] = {
    { "light", "Светлая", "Light", "Fusion",
      0xECE9D8, 0xFFFFFF, 0x000000, 0xA5A294, 0x2F65C0, 0xFFFFFF,
      0xE00000, 0x0000E0, 0xC000C0,
      "QPushButton { border: 1px solid #1C4A7E; border-radius: 3px;"
      "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #FFFFFF, stop:0.85 #F1F0E9, stop:1 #D8D3C6); }"
      "QPushButton:hover { border: 2px solid #F2B544; }"
      "QPushButton:pressed { border: 1px solid #1C4A7E;"
      "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #D3CFC3, stop:1 #E9E7DF); }"
      "QPushButton:disabled { border-color: #C9C6B8; background: #F4F2E9; }" },
    { "dark", "Тёмная", "Dark", "Fusion",
      0x24262B, 0x17181B, 0xE8E8E8, 0x6C7078, 0x3D7BD9, 0xFFFFFF,
      0xFF8A80, 0x8AB8FF, 0xE3A1F5,
      "QPushButton { border: 1px solid #4A4E57; border-radius: 3px; background: #33363D; }"
      "QPushButton:hover { border-color: #8AB8FF; background: #3C4048; }"
      "QPushButton:pressed { background: #1C1E22; }"
      "QPushButton:disabled { border-color: #34373D; background: #282A2F; }"
      // the default check box outlines are invisible on a dark background
      "QRadioButton::indicator, QCheckBox::indicator { width: 11px; height: 11px; border: 1px solid #9AA0AB; background: #17181B; }"
      "QRadioButton::indicator { border-radius: 6px; } QCheckBox::indicator { border-radius: 2px; }"
      "QRadioButton::indicator:checked { border-color: #8AB8FF;"
      "  background: qradialgradient(cx:0.5,cy:0.5,radius:0.5,fx:0.5,fy:0.5, stop:0 #8AB8FF, stop:0.55 #8AB8FF, stop:0.65 #17181B, stop:1 #17181B); }"
      "QCheckBox::indicator:checked { border-color: #8AB8FF; background: #8AB8FF; }" },
    { "classic", "Классическая", "Classic", "windows",
      0xD4D0C8, 0xFFFFFF, 0x000000, 0x808080, 0x0A246A, 0xFFFFFF,
      0xFF0000, 0x0000FF, 0xFF00FF, "" },
};
Theme current = Theme::Light;
const Colors &colors(Theme t) { return themes[int(t)]; }
QString hex(QRgb c) { return QColor(c).name(); }
}

Theme   currentTheme()        { return current; }
QString themeKey(Theme t)     { return QString::fromLatin1(colors(t).key); }
QString themeTitle(Theme t, bool ru) { return QString::fromUtf8(ru ? colors(t).ru : colors(t).en); }

Theme themeFromKey(const QString &key)
{
    for (Theme t : { Theme::Light, Theme::Dark, Theme::Classic })
        if (themeKey(t) == key) return t;
    return Theme::Light;
}

QString buttonRole(int rgb)
{
    switch (rgb) {
    case 0xFF0000: return QStringLiteral("red");
    case 0x0000FF: return QStringLiteral("blue");
    case 0xFF00FF: return QStringLiteral("purple");
    default:       return QString();
    }
}

void applyTheme(Theme theme)
{
    current = theme;
    const Colors &c = colors(theme);

    qApp->setStyleSheet(QString());
    QApplication::setStyle(QString::fromLatin1(c.style));

    QPalette p{QColor(c.window)};                       // light and shadow colours are derived from the background
    p.setColor(QPalette::Base, QColor(c.base));
    p.setColor(QPalette::AlternateBase, QColor(c.window));
    p.setColor(QPalette::ToolTipBase, QColor(c.base));
    p.setColor(QPalette::Highlight, QColor(c.highlight));
    p.setColor(QPalette::HighlightedText, QColor(c.highlightText));
    p.setColor(QPalette::Link, QColor(c.blue));
    for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText }) {
        p.setColor(role, QColor(c.text));
        p.setColor(QPalette::Disabled, role, QColor(c.disabled));
    }
    QApplication::setPalette(p);

    QFont f(QStringLiteral("Tahoma"));
    f.setStyleHint(QFont::SansSerif);
    f.setPixelSize(11);
    QApplication::setFont(f);

    QString css = QString::fromLatin1(c.button);
    css += QStringLiteral("QPushButton { color: %1; } QPushButton[role=\"red\"] { color: %2; }"
                          "QPushButton[role=\"blue\"] { color: %3; } QPushButton[role=\"purple\"] { color: %4; }"
                          "QPushButton:disabled { color: %5; }"
                          "QPushButton[role=\"red\"]:disabled, QPushButton[role=\"blue\"]:disabled,"
                          "QPushButton[role=\"purple\"]:disabled { color: %5; }")
               .arg(hex(c.text), hex(c.red), hex(c.blue), hex(c.purple), hex(c.disabled));
    qApp->setStyleSheet(css);
}
