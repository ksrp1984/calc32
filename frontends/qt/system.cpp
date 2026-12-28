#include "system.h"
#include <QtWidgets>

bool QtClipboard::hasText() const { return !QGuiApplication::clipboard()->text().isEmpty(); }
std::string QtClipboard::text() const { return QGuiApplication::clipboard()->text().toStdString(); }
void QtClipboard::setText(const std::string &text) { QGuiApplication::clipboard()->setText(QString::fromStdString(text)); }

std::string QtSettings::value(const std::string &key) const
{
    return QSettings().value(QString::fromStdString(key)).toString().toStdString();
}

void QtSettings::setValue(const std::string &key, const std::string &value)
{
    QSettings().setValue(QString::fromStdString(key), QString::fromStdString(value));
}

calc32::System qtSystem()
{
    const QLocale locale;
    return { QString(locale.decimalPoint()).toStdString(), QString(locale.groupSeparator()).toStdString(),
             QLocale::system().language() == QLocale::Russian, std::string("Qt ") + qVersion() };
}

QByteArray scaleFactor(const QByteArray &outer, int percent)
{
    const double factor = outer.toDouble() > 0 ? outer.toDouble() : 1;
    return QByteArray::number(factor * percent / 100);
}

void takeOldSettings()
{
    QSettings s;
    if (!s.allKeys().isEmpty()) return;
    const QSettings old(QStringLiteral("reactos-calc-qt"), QStringLiteral("calc"));
    for (const char *k : { "layout", "UseSep", "theme", "pos" })
        if (old.contains(QLatin1String(k))) s.setValue(QLatin1String(k), old.value(QLatin1String(k)));
}
