#include "mainwindow.h"
#include "theme.h"
#include <QtWidgets>
extern "C" {
#include "calc_core.h"
}

int main(int argc, char **argv)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("calc32"));
    QCoreApplication::setApplicationName(QStringLiteral("calc32"));
    QGuiApplication::setDesktopFileName(QStringLiteral("calc32"));
    QIcon icon;
    for (int s : { 16, 24, 32, 48, 128 }) icon.addFile(QStringLiteral(":/res/icon-%1.png").arg(s));
    QApplication::setWindowIcon(icon);

    QSettings s;
    if (s.allKeys().isEmpty()) {                            // settings saved under the former program name
        const QSettings old(QStringLiteral("reactos-calc-qt"), QStringLiteral("calc"));
        for (const char *k : { "layout", "UseSep", "theme", "pos" })
            if (old.contains(QLatin1String(k))) s.setValue(QLatin1String(k), old.value(QLatin1String(k)));
    }
    applyTheme(themeFromKey(s.value(QStringLiteral("theme")).toString()));
    core_reset();
    applyLocale(QLocale());
    core_set_layout(qBound(0, s.value(QStringLiteral("layout"), int(LAYOUT_STANDARD)).toInt(), 2));
    core_set_grouping(s.value(QStringLiteral("UseSep"), false).toBool());

    MainWindow w(isRussian(languageFromKey(s.value(QStringLiteral("language")).toString())));
    if (s.contains(QStringLiteral("pos"))) w.move(s.value(QStringLiteral("pos")).toPoint());
    w.show();
    return app.exec();
}
