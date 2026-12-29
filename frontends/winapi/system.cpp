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

static std::wstring appData()
{
    wchar_t folder[MAX_PATH] = L"";
    const DWORD length = GetEnvironmentVariableW(L"APPDATA", folder, MAX_PATH);
    return length && length < MAX_PATH ? std::wstring(folder) + L"\\calc32" : std::wstring();
}

std::wstring IniSettings::folder = appData();
static const wchar_t *const section = L"calc32";

std::string IniSettings::value(const std::string &key) const
{
    wchar_t text[256] = L"";
    if (!folder.empty()) GetPrivateProfileStringW(section, wide(key).c_str(), L"", text, 256, file().c_str());
    return narrow(text);
}

void IniSettings::setValue(const std::string &key, const std::string &value)
{
    if (folder.empty()) return;                             // or Windows would look for the file in its own folder
    CreateDirectoryW(folder.c_str(), nullptr);
    WritePrivateProfileStringW(section, wide(key).c_str(), wide(value).c_str(), file().c_str());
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
