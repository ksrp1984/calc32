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
