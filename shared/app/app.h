// Behaviour of the calculator window, the same for every frontend: what each button, key and menu item does,
// what is shown afterwards, what is saved. The calculation itself is in core/, of which there is one per process.
#pragma once
#include "units.h"
#include "window.h"

namespace calc32 {

class App : public Events {
public:
    App(Window &window, Clipboard &clipboard, Settings &settings, System system);
    ~App() override;
    App(const App &) = delete;
    App &operator=(const App &) = delete;
    void start();                                       // reads the settings and shows the window

    void command(int id) override;
    bool key(const KeyPress &press) override;
    void choose(int list, int index) override;
    void menuOpening() override;
    void closed(Form form) override;

private:
    void setLayout(int layout);
    void setLanguage(int language);
    void setTheme(int theme);
    void setScale(int scale);
    void togglePart(bool &shown, const char *key);
    void buildPage();
    void refresh();
    State state() const;
    void copy();
    void openStatistics();
    bool statisticsCommand(int id);
    bool has(int id) const;                             // is there such a control in the current mode
    static int hasControl(int id, void *app);           // the same for core/

    Window    &m_window;
    Clipboard &m_clipboard;
    Settings  &m_settings;
    const System m_system;
    Page     m_page;
    Units    m_units;
    int  m_language = 0;                                // chosen: 0 as in the system, 1 the first of languages()
    const Language *m_lang;                             // of the interface; the number format always follows the system
    std::vector<Theme> m_themes;                        // of the window
    int  m_theme = 0;
    int  m_scale = 0;                                   // chosen: index into scales
    int  m_startScale = 0;                              // a window that cannot change it has this one until a restart
    bool m_decimalMenu = true;                          // the menu was built for Dec
    bool m_canPaste = true;
    bool m_history = false;                             // the history panel is open
    bool m_expression = false;                          // the expression line is shown
    bool m_bits = false;                                // the bits of the number are shown
    bool m_statistics = false;                          // the statistics window is open
};

} // namespace calc32
