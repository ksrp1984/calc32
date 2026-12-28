// The clipboard, the settings file and the locale, as Qt sees them
#pragma once
#include "window.h"
#include <QByteArray>

class QtClipboard : public calc32::Clipboard {
public:
    bool hasText() const override;
    std::string text() const override;
    void setText(const std::string &text) override;
};

class QtSettings : public calc32::Settings {
public:
    std::string value(const std::string &key) const override;
    void setValue(const std::string &key, const std::string &value) override;
};

calc32::System qtSystem();

// QT_SCALE_FACTOR for Options -> Scale: percent of the factor that the user has set, if any
QByteArray scaleFactor(const QByteArray &outer, int percent);

// At the first start: the settings that were saved under the former name of the program
void takeOldSettings();
