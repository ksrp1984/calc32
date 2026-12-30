// The window of the calculator, made of the controls of Windows; the colours come from draw.cpp
#pragma once
#include "draw.h"
#include "history.h"
#include <map>
#include <memory>

class MainWindow : public calc32::Window {
public:
    explicit MainWindow(int percent = 100);             // Options -> Scale, multiplied by the one of the monitor
    ~MainWindow() override;
    HWND window() const { return m_main.window; }
    HWND statistics() const { return m_stat.window; }
    HWND control(int id) const;
    HistoryView *history() const { return m_history.get(); }
    const Painter &painter() const { return m_painter; }
    bool translate(const MSG &m);                       // from the message loop; true: the key was for the calculator
    void show();                                        // where it was closed, if there still is a screen

    void setEvents(calc32::Events *events) override { m_events = events; }
    std::vector<calc32::Theme> themes() const override;
    void setTheme(const std::string &key) override;
    void buildForm(calc32::Form form, const calc32::Page &page) override;
    void closeStatistics() override;
    void activateForm(calc32::Form form) override;
    void focusKeys() override;
    void buildMenu(const std::vector<calc32::Menu> &menu) override;
    void showState(const calc32::State &state) override;
    void flashButton(int id) override;
    void showAbout(const std::string &name, const std::string &version, const std::string &text) override;
    bool ask(const std::string &title, const std::string &text, const std::string &yes, const std::string &no) override;
    bool setScale(int percent) override;
    std::string selectedText() const override;
    int selectedRow() const override;

private:
    struct FormWindow {
        HWND window = nullptr;
        calc32::Page page;
        std::map<int, HWND> controls;                   // those that are windows; frames and labels are drawn by the form
        calc32::State state;
    };
    struct MenuItem { std::wstring text; bool bar, bullet, submenu, broom; };
    using Items = std::vector<std::unique_ptr<MenuItem>>;

    static LRESULT CALLBACK formProc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK controlProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    LRESULT message(FormWindow &form, HWND window, UINT, WPARAM, LPARAM);
    LRESULT controlMessage(HWND, UINT, WPARAM, LPARAM);
    void create(FormWindow &form, DWORD style, DWORD extended, HWND owner);
    void createControls(FormWindow &form);
    void destroyControls(FormWindow &form);
    void layOut(FormWindow &form);                      // the size of the window, places and fonts
    void rescale(int dpi);
    void paint(FormWindow &form, HDC dc);
    void drawControl(FormWindow &form, const DRAWITEMSTRUCT &item);
    void drawCombo(HWND box, HDC dc);
    void showControl(FormWindow &form, const calc32::Control &c, const calc32::ItemState &now, const calc32::ItemState &before, bool first);
    void setDisplay(const std::string &text);
    void placeDisplay();                                // long numbers get a smaller font
    void drawStack(HDC dc, RECT line);                  // line: the place of the first one
    std::wstring shownExpression(HDC dc);               // without its beginning, if it is too long
    void tip(HWND window, HWND control, const std::wstring &text, const RECT *place = nullptr);
    const calc32::Control *find(const FormWindow &form, int id) const;
    RECT scaled(const calc32::Rect &r) const;
    void command(int id) { if (m_events) m_events->command(id); }
    void userCommand(int id);
    bool pressKey(const calc32::KeyPress &press);

    HMENU fillMenu(HMENU menu, const std::vector<calc32::Menu> &items, bool bar, bool exclusive, Items &kept);
    void colourMenu(HMENU menu, const char *key) const;
    void showMenuState();
    void addBroom(HMENU bar, Items &kept);              // the item at the right end of the menu bar
    void drawBroom(const DRAWITEMSTRUCT &item);
    int broomMargin() const;                            // it ends where the controls end
    void broomTip(UINT message);
    void contextMenu(const std::vector<calc32::Menu> &items, POINT place);
    RECT displayPlace() const;                          // on the screen: the number and what is drawn above it
    bool displayMenu(LPARAM place);                     // false: not on the display
    void save();                                        // where the window is, and what the calculator wants to keep

    calc32::Events *m_events = nullptr;
    int m_percent, m_dpi = 96;
    double m_scale = 1;
    Painter m_painter;
    FormWindow m_main, m_stat;
    std::unique_ptr<HistoryView> m_history;
    HWND m_broomTip = nullptr, m_tips = nullptr, m_hot = nullptr;             // m_hot: the control under the mouse
    std::vector<calc32::Menu> m_menu;
    Items m_menuItems;
    calc32::State m_state;                              // of the menu
    std::map<UINT_PTR, HWND> m_flashing;
};
