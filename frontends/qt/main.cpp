#include "app.h"
#include "layout.h"
#include "mainwindow.h"
#include "system.h"
#include <QtWidgets>

int main(int argc, char **argv)
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QCoreApplication::setOrganizationName(QStringLiteral("calc32"));
    QCoreApplication::setApplicationName(QStringLiteral("calc32"));

    // Options -> Scale: Qt reads the scale only once, here. It is multiplied by the scale of the system
    const int percent = calc32::scales[calc32::scaleFromKey(QtSettings().value("scale"))];
    const QByteArray outer = qgetenv("QT_SCALE_FACTOR");        // may be set by the user
    if (percent != 100) qputenv("QT_SCALE_FACTOR", scaleFactor(outer, percent));
    QApplication app(argc, argv);
    QGuiApplication::setDesktopFileName(QStringLiteral("calc32"));
    QIcon icon;
    for (int s : { 16, 24, 32, 48, 128 }) icon.addFile(QStringLiteral(":/res/icon-%1.png").arg(s));
    QApplication::setWindowIcon(icon);

    takeOldSettings();

    MainWindow w(percent);
    QtClipboard clipboard;
    QtSettings settings;
    calc32::App calculator(w, clipboard, settings, qtSystem());
    calculator.start();
    w.restorePlace();
    w.show();
    const int code = app.exec();

    if (w.restartRequested()) {
        if (outer.isEmpty()) qunsetenv("QT_SCALE_FACTOR"); else qputenv("QT_SCALE_FACTOR", outer);
        QProcess::startDetached(QCoreApplication::applicationFilePath(), QCoreApplication::arguments().mid(1));
    }
    return code;
}
