#include "theme.h"
#include <QtWidgets>

static void initResources() { Q_INIT_RESOURCE(themes); }        // of a static library

static Theme readTheme(const QString &key, const QString &css)
{
    // Theme { name: "Dark"; window: #24262B; }: a style sheet has no names, and it cannot set the colours that Qt paints with
    QMap<QString, QString> values;
    const QString block = QRegularExpression(QStringLiteral("Theme\\s*\\{([^}]*)\\}")).match(css).captured(1);
    for (const QString &line : block.split(QLatin1Char(';')))
        values[line.section(QLatin1Char(':'), 0, 0).trimmed()] = line.section(QLatin1Char(':'), 1).remove(QLatin1Char('"')).trimmed();
    auto color = [&values](const char *name) { return QColor(values.value(QLatin1String(name))); };

    QPalette p{color("window")};                        // light and shadow colours are derived from the background
    p.setColor(QPalette::Base, color("base"));
    p.setColor(QPalette::AlternateBase, color("window"));
    p.setColor(QPalette::ToolTipBase, color("base"));
    p.setColor(QPalette::Highlight, color("highlight"));
    p.setColor(QPalette::HighlightedText, color("highlighted-text"));
    p.setColor(QPalette::Link, color("link"));
    for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText }) {
        p.setColor(role, color("text"));
        p.setColor(QPalette::Disabled, role, color("disabled-text"));
    }
    return { key, values.value(QStringLiteral("name")), values.value(QStringLiteral("style")), p, css };
}

const QList<Theme> &themes()
{
    static const QList<Theme> all = [] {
        initResources();
        QList<Theme> list;
        for (const QFileInfo &info : QDir(QStringLiteral(":/themes")).entryInfoList(QDir::Files, QDir::Name)) {
            QFile file(info.filePath());
            if (!file.open(QIODevice::ReadOnly)) continue;
            const Theme theme = readTheme(info.baseName(), QString::fromUtf8(file.readAll()));
            list.insert(theme.key == QLatin1String("light") ? 0 : list.size(), theme);
        }
        return list;
    }();
    return all;
}

const char *roleName(calc32::Role role)
{
    static const char *const names[] = { "", "digit", "operator", "equals", "function", "simple", "memory", "clear", "statistics", "bit-number" };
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

static const Theme *applied;                            // and what Qt had then
static QPointer<QStyle> style;
static QPalette palette;

QString lostTheme()
{
    if (applied && (QApplication::style() != style || QApplication::palette() != palette)) return applied->key;
    limitFonts();
    return {};
}

void applyTheme(const QString &key)
{
    const Theme *theme = &themes().first();
    for (const Theme &t : themes()) if (t.key == key) theme = &t;

    qApp->setStyleSheet(QString());
    QApplication::setStyle(theme->style);
    QApplication::setPalette(theme->palette);           // before the style sheet, which can use it: palette(base)

    QFont f(QStringLiteral("Tahoma"));
    f.setStyleHint(QFont::SansSerif);
    f.setPixelSize(11);
    QApplication::setFont(f);

    // Sizes are not a matter of a theme. Qt does not draw border-bottom alone, the other sides need a style, too
    QString css = QStringLiteral("#expression { font-size: 12px; border: 0px solid; border-bottom-width: 1px; }"
                                 "QPushButton[role=\"bit\"] { margin: 1px; } QLabel[role=\"bit-number\"] { font-size: 10px; }");
    // What a theme draws instead of the style has no size of its own; the buttons of the calculator have a fixed one
    if (theme->css.contains(QRegularExpression(QStringLiteral("QPushButton\\s*\\{[^}]*(background|border)"))))
        css += QStringLiteral("QMessageBox QPushButton { min-width: 57px; padding: 4px 8px; }");
    if (theme->css.contains(QLatin1String("::indicator")))
        css += QStringLiteral("QRadioButton::indicator, QCheckBox::indicator { width: 11px; height: 11px; }");
    if (theme->css.contains(QLatin1String("::down-arrow")))     // a triangle made of three borders
        css += QStringLiteral("QComboBox::drop-down { width: 20px; } QComboBox::down-arrow { width: 0px; height: 0px; }");
    qApp->setStyleSheet(css + theme->css);
    limitFonts();                                       // the style sheet has brought back the fonts of the desktop

    applied = theme;
    style = QApplication::style();
    palette = QApplication::palette();
}
