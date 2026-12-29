#include "history.h"
#include <windowsx.h>
#include <algorithm>

static const int MARGIN = 6, SMALL_FONT = 11, RESULT_FONT = 17, RESULT_FONT_MIN = 11, EXPRESSION_LINES = 3;     // pixels, lines

static int widthOf(HDC dc, const std::wstring &s) { SIZE size; GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size); return size.cx; }
static int lineHeight(HDC dc) { TEXTMETRICW m; GetTextMetricsW(dc, &m); return m.tmHeight; }

// At spaces if there are any; the last line that is allowed ends with "..."
static std::vector<std::wstring> wrap(HDC dc, std::wstring text, int width, size_t maxLines)
{
    std::vector<std::wstring> lines;
    while (!text.empty()) {
        SIZE size;
        int fits = 0;
        GetTextExtentExPointW(dc, text.c_str(), int(text.size()), width, &fits, nullptr, &size);
        if (fits >= int(text.size())) { lines.push_back(text); break; }
        if (lines.size() + 1 == maxLines) {
            while (!text.empty() && widthOf(dc, text + L"…") > width) text.pop_back();
            lines.push_back(text + L"…");
            break;
        }
        size_t end = size_t(std::max(fits, 1));
        const size_t space = text.rfind(L' ', end);
        if (space != std::wstring::npos && space > 0) end = space;
        lines.push_back(text.substr(0, end));
        text.erase(0, text.find_first_not_of(L' ', end));
    }
    return lines;
}

HistoryView::HistoryView(HWND parent, Painter &painter) : m_painter(painter)
{
    static const ATOM type = [] {
        WNDCLASSW c {};
        c.style = CS_DBLCLKS;
        c.lpfnWndProc = proc;
        c.hInstance = GetModuleHandleW(nullptr);
        c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        c.lpszClassName = L"Calc32History";
        return RegisterClassW(&c);
    }();
    CreateWindowExW(0, LPCWSTR(ULONG_PTR(type)), L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 10, 10, parent, nullptr, GetModuleHandleW(nullptr), this);
}

LRESULT CALLBACK HistoryView::proc(HWND window, UINT message, WPARAM w, LPARAM l)
{
    if (message == WM_NCCREATE) {
        auto *created = static_cast<HistoryView *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
        created->m_window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, LONG_PTR(created));
    }
    auto *view = reinterpret_cast<HistoryView *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return view ? view->message(message, w, l) : DefWindowProcW(window, message, w, l);
}

void HistoryView::setLines(const std::vector<std::string> &lines)
{
    std::vector<Entry> entries;
    for (const std::string &line : lines) {
        const size_t end = line.find('\n');
        Entry e;
        e.expression = wide(line.substr(0, end));
        if (end != std::string::npos) e.result = wide(line.substr(end + 1));
        entries.push_back(e);
    }
    if (entries.size() == m_entries.size() && std::equal(entries.begin(), entries.end(), m_entries.begin(),
        [](const Entry &a, const Entry &b) { return a.expression == b.expression && a.result == b.result; })) return;     // keep the selection and the position
    m_entries = std::move(entries);
    m_selected = -1;
    m_offset = 0;
    layOut();
}

void HistoryView::measure(HDC dc, int width)
{
    const int text = std::max(width - 2 * m_painter.px(MARGIN), 1);
    int top = 0;
    for (Entry &e : m_entries) {
        SelectObject(dc, m_painter.font(SMALL_FONT));
        const int line = lineHeight(dc);
        e.upper = wrap(dc, e.expression, text, EXPRESSION_LINES);
        for (e.font = RESULT_FONT; e.font > RESULT_FONT_MIN; e.font--) {
            SelectObject(dc, m_painter.font(e.font));
            if (widthOf(dc, e.result) < text) break;
        }
        SelectObject(dc, m_painter.font(e.font));
        e.lower = wrap(dc, e.result, text, 1000);           // a number is never cut off
        e.top = top;
        e.height = 2 * m_painter.px(MARGIN) + int(e.upper.size()) * line + int(e.lower.size()) * lineHeight(dc);
        top += e.height;
    }
    m_height = top;
}

void HistoryView::layOut()
{
    HDC dc = GetDC(m_window);
    const int saved = SaveDC(dc);
    RECT r;
    ShowScrollBar(m_window, SB_VERT, FALSE);
    GetClientRect(m_window, &r);
    measure(dc, r.right);
    if (m_height > r.bottom) {                              // the scroll bar takes a part of the width
        ShowScrollBar(m_window, SB_VERT, TRUE);
        GetClientRect(m_window, &r);
        measure(dc, r.right);
    }
    RestoreDC(dc, saved);
    ReleaseDC(m_window, dc);
    scroll(m_offset);
    InvalidateRect(m_window, nullptr, FALSE);
}

void HistoryView::scroll(int to)
{
    RECT r;
    GetClientRect(m_window, &r);
    m_offset = std::max(std::min(to, m_height - int(r.bottom)), 0);
    if (m_height > r.bottom) {
        const SCROLLINFO info { sizeof info, SIF_ALL, 0, std::max(m_height - 1, 0), UINT(r.bottom), m_offset, 0 };
        SetScrollInfo(m_window, SB_VERT, &info, TRUE);
    }
    InvalidateRect(m_window, nullptr, FALSE);
}

void HistoryView::select(int row)
{
    if (row == m_selected) return;
    m_selected = row;
    InvalidateRect(m_window, nullptr, FALSE);
}

std::wstring HistoryView::selectedResult() const { return m_selected < 0 ? std::wstring() : m_entries[size_t(m_selected)].result; }

int HistoryView::at(int y) const
{
    for (size_t i = 0; i < m_entries.size(); i++)
        if (y + m_offset >= m_entries[i].top && y + m_offset < m_entries[i].top + m_entries[i].height) return int(i);
    return -1;
}

RECT HistoryView::place(int row) const
{
    RECT r;
    GetClientRect(m_window, &r);
    const Entry &e = m_entries[size_t(row)];
    return { 0, e.top - m_offset, r.right, e.top - m_offset + e.height };
}

void HistoryView::paint(HDC dc, const RECT &r)
{
    m_painter.fill(dc, r, m_painter.fieldBackground());
    for (size_t i = 0; i < m_entries.size(); i++) {
        const Entry &e = m_entries[i];
        const RECT line = place(int(i));
        if (line.bottom <= 0 || line.top >= r.bottom) continue;
        const bool selected = int(i) == m_selected;
        if (selected) m_painter.fill(dc, line, m_painter.palette("highlight"));
        RECT part = { line.left + m_painter.px(MARGIN), line.top + m_painter.px(MARGIN), line.right - m_painter.px(MARGIN), 0 };
        auto draw = [&](const std::vector<std::wstring> &text, int font, COLORREF color) {
            SelectObject(dc, m_painter.font(font));
            const int height = lineHeight(dc);
            for (const std::wstring &s : text) {
                part.bottom = part.top + height;
                m_painter.text(dc, part, s, color, m_painter.font(font), DT_RIGHT);
                part.top += height;
            }
        };
        draw(e.upper, SMALL_FONT, m_painter.pale(selected));
        draw(e.lower, e.font, m_painter.palette(selected ? "highlighted-text" : "text"));
    }
}

LRESULT HistoryView::message(UINT message, WPARAM w, LPARAM l)
{
    switch (message) {
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT:
    case WM_PAINT: {
        PAINTSTRUCT p;
        RECT r;
        GetClientRect(m_window, &r);
        if (message == WM_PRINTCLIENT) { paint(HDC(w), r); return 0; }
        HDC dc = BeginPaint(m_window, &p);
        {
            Canvas canvas(dc, r);
            const int saved = SaveDC(canvas.dc());
            paint(canvas.dc(), r);
            RestoreDC(canvas.dc(), saved);
        }
        EndPaint(m_window, &p);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        select(at(GET_Y_LPARAM(l)));
        if (m_selected >= 0 && chosen) chosen();
        return 0;
    case WM_LBUTTONDBLCLK: {
        const int row = at(GET_Y_LPARAM(l));
        if (row >= 0 && opened) opened(row);
        return 0;
    }
    case WM_RBUTTONUP: {
        POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        const int row = at(p.y);
        ClientToScreen(m_window, &p);
        if (row >= 0 && menu) menu(p);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        m_wheel += GET_WHEEL_DELTA_WPARAM(w);               // a touch pad sends small parts
        const int steps = m_wheel / WHEEL_DELTA;
        m_wheel %= WHEEL_DELTA;
        scroll(m_offset - steps * m_painter.px(60));
        return 0;
    }
    case WM_VSCROLL: {
        SCROLLINFO info { sizeof info, SIF_ALL, 0, 0, 0, 0, 0 };
        GetScrollInfo(m_window, SB_VERT, &info);
        const int line = m_painter.px(20), page = int(info.nPage);
        switch (LOWORD(w)) {
        case SB_LINEUP:   scroll(m_offset - line); break;
        case SB_LINEDOWN: scroll(m_offset + line); break;
        case SB_PAGEUP:   scroll(m_offset - page); break;
        case SB_PAGEDOWN: scroll(m_offset + page); break;
        case SB_TOP:      scroll(0); break;
        case SB_BOTTOM:   scroll(m_height); break;
        case SB_THUMBTRACK: case SB_THUMBPOSITION: scroll(info.nTrackPos); break;
        }
        return 0;
    }
    }
    return DefWindowProcW(m_window, message, w, l);
}
