#include "system.h"
#include "draw.h"
#include <algorithm>
#include <cstring>

struct OpenClipboardNow {                                   // another program may have it open for a moment
    bool ok = false;
    OpenClipboardNow() { for (int i = 0; i < 10 && !(ok = OpenClipboard(nullptr)); i++) Sleep(10); }
    ~OpenClipboardNow() { if (ok) CloseClipboard(); }
};

bool WinClipboard::hasText() const { return IsClipboardFormatAvailable(CF_UNICODETEXT); }

std::string WinClipboard::text() const
{
    const OpenClipboardNow open;
    const HANDLE data = open.ok ? GetClipboardData(CF_UNICODETEXT) : nullptr;
    const auto *text = data ? static_cast<const wchar_t *>(GlobalLock(data)) : nullptr;
    if (!text) return {};
    const std::string result = narrow(text);
    GlobalUnlock(data);
    return result;
}

void WinClipboard::setText(const std::string &text)
{
    const std::wstring s = wide(text);
    const OpenClipboardNow open;
    if (!open.ok) return;
    EmptyClipboard();
    const size_t bytes = (s.size() + 1) * sizeof(wchar_t);
    const HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!data) return;
    std::memcpy(GlobalLock(data), s.c_str(), bytes);
    GlobalUnlock(data);
    if (!SetClipboardData(CF_UNICODETEXT, data)) GlobalFree(data);
}

const wchar_t *RegistrySettings::path = L"Software\\calc32";

std::string RegistrySettings::value(const std::string &key) const
{
    wchar_t text[256];
    DWORD size = sizeof text;
    if (RegGetValueW(HKEY_CURRENT_USER, path, wide(key).c_str(), RRF_RT_REG_SZ, nullptr, text, &size) != ERROR_SUCCESS) return {};
    return narrow(text);
}

void RegistrySettings::setValue(const std::string &key, const std::string &value)
{
    const std::wstring text = wide(value);
    RegSetKeyValueW(HKEY_CURRENT_USER, path, wide(key).c_str(), REG_SZ, text.c_str(), DWORD((text.size() + 1) * sizeof(wchar_t)));
}

static std::string locale(LCTYPE what)
{
    wchar_t text[16] = L"";
    GetLocaleInfoW(LOCALE_USER_DEFAULT, what, text, 16);
    return narrow(text);
}

calc32::System windowsSystem()
{
    wchar_t name[LOCALE_NAME_MAX_LENGTH] = L"";
    LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), name, LOCALE_NAME_MAX_LENGTH, 0);
    std::string language = narrow(name);
    std::replace(language.begin(), language.end(), '-', '_');
    return { locale(LOCALE_SDECIMAL), locale(LOCALE_STHOUSAND), language, "Windows API" };
}
