// The clipboard, the settings (in the registry) and what the calculator wants to know about Windows
#pragma once
#include "window.h"

class WinClipboard : public calc32::Clipboard {
public:
    bool hasText() const override;
    std::string text() const override;
    void setText(const std::string &text) override;
};

class RegistrySettings : public calc32::Settings {      // HKEY_CURRENT_USER\Software\calc32
public:
    std::string value(const std::string &key) const override;
    void setValue(const std::string &key, const std::string &value) override;
    static const wchar_t *path;                         // the tests have their own
};

calc32::System windowsSystem();
