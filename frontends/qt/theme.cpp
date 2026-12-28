#include "theme.h"
#include <QtWidgets>

namespace {
// Button background; without one, the Qt style draws it
struct Look { const char *key, *style, *button; };
const Look looks[] = {
    { "light", "Fusion",
      "QPushButton { border: 1px solid #1C4A7E; border-radius: 3px;"
      "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #FFFFFF, stop:0.85 #F1F0E9, stop:1 #D8D3C6); }"
      "QPushButton:hover { border: 2px solid #F2B544; }"
      "QPushButton:pressed { border: 1px solid #1C4A7E;"
      "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #D3CFC3, stop:1 #E9E7DF); }"
      "QPushButton:disabled { border-color: #C9C6B8; background: #F4F2E9; }" },
    { "dark", "Fusion",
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
    { "classic", "windows", "" },
};

const Look &look(const calc32::Theme &theme)
{
    for (const Look &l : looks)
        if (qstrcmp(l.key, theme.key) == 0) return l;
    return looks[0];
}
QString hex(QRgb c) { return QColor(c).name(); }
QRgb mix(QRgb a, QRgb b, int percent)                   // of a
{
    auto channel = [=](int x, int y) { return (x * percent + y * (100 - percent)) / 100; };
    return qRgb(channel(qRed(a), qRed(b)), channel(qGreen(a), qGreen(b)), channel(qBlue(a), qBlue(b)));
}
}

const char *roleName(calc32::Role role)
{
    static const char *const names[] = { "", "red", "blue", "purple", "faint" };
    return names[int(role)];
}

// The fonts of the desktop are stronger than ours and welcome, but the places in the window have fixed sizes: larger letters would be cut off
static void limitFonts()
{
    const int largest = 13;                             // 10 points
    for (const char *kind : { "QPushButton", "QRadioButton", "QCheckBox", "QLabel", "QListView", "QMenuBar" }) {
        QFont f = QApplication::font(kind);
        if (QFontInfo(f).pixelSize() <= largest) continue;
        f.setPixelSize(largest);
        QApplication::setFont(f, kind);
    }
}

static const calc32::Theme *applied;                    // and what Qt had then
static QPointer<QStyle> style;
static QPalette palette;

const calc32::Theme *lostTheme()
{
    if (applied && (QApplication::style() != style || QApplication::palette() != palette)) return applied;
    limitFonts();
    return nullptr;
}

void applyTheme(const calc32::Theme &c)
{
    qApp->setStyleSheet(QString());
    QApplication::setStyle(QString::fromLatin1(look(c).style));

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

    QString css = QString::fromLatin1(look(c).button);
    css += QStringLiteral("QPushButton { color: %1; } QPushButton[role=\"red\"] { color: %2; }"
                          "QPushButton[role=\"blue\"] { color: %3; } QPushButton[role=\"purple\"] { color: %4; }"
                          "QPushButton:disabled { color: %5; }"
                          "QPushButton[role=\"red\"]:disabled, QPushButton[role=\"blue\"]:disabled,"
                          "QPushButton[role=\"purple\"]:disabled { color: %5; }")
               .arg(hex(c.text), hex(c.red), hex(c.blue), hex(c.purple), hex(c.disabled));
    if (*look(c).button)                                // a border of our own leaves no room around the text; those of the calculator have a fixed size
        css += QStringLiteral("QMessageBox QPushButton { min-width: 57px; padding: 4px 8px; }");
    // Qt does not draw border-bottom alone, the other sides need a style, too
    css += QStringLiteral("#expression { font-size: 12px; color: %1; border: 0px solid %2; border-bottom-width: 1px; }")
               .arg(hex(mix(c.text, c.base, 70)), hex(mix(c.text, c.base, 25)));
    // The bits: cells without a frame, 1 on the colour of a selection. One that cannot be pressed recedes into the window
    css += QStringLiteral("QPushButton[role=\"bit\"] { border: 0px; border-radius: 2px; margin: 1px; background: %1; color: %2; }"
                          "QPushButton[role=\"bit\"]:checked { background: %3; color: %4; }"
                          "QPushButton[role=\"bit\"]:hover { border: 1px solid %3; }"
                          "QPushButton[role=\"bit\"]:disabled { background: %5; color: %6; }"
                          "QLabel[role=\"faint\"] { font-size: 10px; color: %7; }")
               .arg(hex(c.base), hex(mix(c.text, c.base, 75)), hex(mix(c.highlight, 0, 90)), hex(c.highlightText),
                    hex(mix(c.base, c.window, 40)), hex(mix(c.disabled, c.window, 60)), hex(mix(c.text, c.window, 60)));
    qApp->setStyleSheet(css);
    limitFonts();                                       // the style sheet has brought back the fonts of the desktop

    applied = &c;
    style = QApplication::style();
    palette = QApplication::palette();
}
