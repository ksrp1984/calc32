// Everything that depends on the theme is drawn here; the rest of the frontend knows no colours.
// The themes are the files of shared/themes
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "stylesheet.h"
#include "window.h"
#include <windows.h>
#include <string>
#include <vector>

struct Theme {
    std::string key;                            // "dark" from dark.qss
    calc32::StyleSheet style;
};
const std::vector<Theme> &themes();             // "light", then the others by key

std::wstring wide(const std::string &utf8);
std::string narrow(const std::wstring &utf16);
const char *roleName(calc32::Role role);

// Starts and ends GDI+, which draws the round corners
class Drawing {
public:
    Drawing();
    ~Drawing();
private:
    ULONG_PTR m_token = 0;
};

// Draws into memory first, so that nothing flickers
class Canvas {
public:
    Canvas(HDC target, const RECT &area);
    ~Canvas();
    HDC dc() const { return m_dc; }
private:
    HDC m_target, m_dc;
    HBITMAP m_bitmap;
    HGDIOBJ m_old;
    RECT m_area;
};

class Painter {
public:
    void set(const Theme &theme, double scale);
    ~Painter();
    const Theme &theme() const { return *m_theme; }
    int px(double size) const;                              // of a size at 100%
    COLORREF palette(const char *key) const;
    bool dark() const;
    HFONT font(int size = 11, bool bold = false);           // kept until set()
    HFONT barFont();                                        // Windows decides how high the menu bar is, whatever our scale
    void setBarHeight(int height) { m_barHeight = height; }
    int barHeight() const { return m_barHeight; }

    void fill(HDC dc, const RECT &r, COLORREF color) const;
    void button(HDC dc, const RECT &r, const std::wstring &text, const calc32::Part &part);
    void mark(HDC dc, const RECT &r, const std::wstring &text, calc32::Part part, bool round);      // a radio button or a check box
    void broom(HDC dc, const RECT &r, const calc32::Part &part) const;
    // The inside is filled, too. Box: the thin frame around a group
    enum Frame { Field, Indicator, Box };
    COLORREF frame(HDC dc, const RECT &r, Frame kind) const;            // returns the background
    void combo(HDC dc, const RECT &r, const std::wstring &text, bool hover);
    void text(HDC dc, RECT r, const std::wstring &text, COLORREF color, HFONT font, UINT format) const;
    COLORREF comboBackground() const;
    COLORREF fieldBackground() const;
    COLORREF pale(bool selected) const;                     // the expressions of the history
    struct MenuLook { bool bar = false, selected = false, disabled = false, checked = false, bullet = false, submenu = false, hidePrefix = false; };
    void menuItem(HDC dc, const RECT &r, const std::wstring &text, const MenuLook &look);
    SIZE menuItemSize(const std::wstring &text, bool bar);          // an empty text is a separator

private:
    void box(HDC dc, const RECT &r, const calc32::Look &look) const;
    void bevel(HDC dc, const RECT &r, bool sunken, bool thick) const;   // as the style "Windows" does it
    const Theme *m_theme = nullptr;
    double m_scale = 1;
    int m_barHeight = 19;
    std::vector<std::pair<std::pair<int, bool>, HFONT>> m_fonts;
};
