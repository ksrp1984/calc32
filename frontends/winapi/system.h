// The clipboard, the settings and what the calculator wants to know about Windows
#pragma once
#include "window.h"
#include <string>

class WinClipboard : public calc32::Clipboard {
public:
    bool hasText() const override;
    std::string text() const override;
    void setText(const std::string &text) override;
};

class IniSettings : public calc32::Settings {           // %APPDATA%\calc32\calc32.ini
public:
    std::string value(const std::string &key) const override;
    void setValue(const std::string &key, const std::string &value) override;
    static std::wstring file() { return folder + L"\\calc32.ini"; }
    static std::wstring folder;                         // the tests have their own
};

calc32::System windowsSystem();
