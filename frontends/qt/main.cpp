#include "app.h"
#include "mainwindow.h"
#include "system.h"
#include <QtWidgets>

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

    MainWindow w;
    QtClipboard clipboard;
    QtSettings settings;
    calc32::App calculator(w, clipboard, settings, qtSystem());
    calculator.start();
    if (s.contains(QStringLiteral("pos"))) w.move(s.value(QStringLiteral("pos")).toPoint());
    w.show();
    return app.exec();
}
