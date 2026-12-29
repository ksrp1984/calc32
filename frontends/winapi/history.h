// The list of the history: expressions small, results large, at the right edge. A list box of Windows does not have lines of any height
#pragma once
#include "draw.h"
#include <functional>

class HistoryView {
public:
    HistoryView(HWND parent, Painter &painter);
    HWND window() const { return m_window; }
    void setLines(const std::vector<std::string> &lines);           // "expression\nresult"
    void layOut();                                                  // after another size, scale or theme
    void select(int row);                                           // -1: none
    int row() const { return m_selected; }
    std::wstring selectedResult() const;
    RECT place(int row) const;                                      // in the window

    std::function<void()> chosen;                                   // one was selected with the mouse
    std::function<void(int)> opened;                                // double click
    std::function<void(POINT)> menu;                                // right button on a line; place on the screen

private:
    struct Entry { std::wstring expression, result; std::vector<std::wstring> upper, lower; int font = 0, top = 0, height = 0; };
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT message(UINT, WPARAM, LPARAM);
    void measure(HDC dc, int width);
    void scroll(int to);
    int at(int y) const;
    void paint(HDC dc, const RECT &r);

    HWND m_window = nullptr;
    Painter &m_painter;
    std::vector<Entry> m_entries;
    int m_selected = -1, m_offset = 0, m_height = 0, m_wheel = 0;
};
