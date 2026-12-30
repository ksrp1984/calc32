// What the calculator needs from a window library, and what it tells the calculator.
// Interfaces only: a new frontend implements Window, Clipboard and Settings, and passes the user's actions to Events.
// Texts are UTF-8, sizes are pixels at 100% scale, id is an IDC_* or IDM_* number from resource.h.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace calc32 {

enum class Form { Main, Statistics };

struct Menu {
    int id;                                     // 0: a separator or a submenu
    std::string text;                           // "&" marks the access key, the shortcut follows "\t"; empty: a separator
    bool checkable;
    bool exclusive;                             // submenu: exactly one of its items is checked
    std::vector<Menu> items;                    // not empty: a submenu
};

enum class Kind { Button, Radio, Check, Frame, Label, Indicator, Display, Combo, List, History, Broom, Bit };
// The groups of buttons that a theme can draw differently. Simple: Sqrt, %, 1/x, pi; Statistics: Sta and the four below it;
// BitNumber: a label, smaller than the others
enum class Role { Plain, Digit, Operator, Equals, Function, Simple, Memory, Clear, Statistics, BitNumber };
struct Rect { int x, y, w, h; };

// Broom: a small button with a picture, the text is its tool tip. It belongs to the right end of the menu bar; its
// place on the page is for systems where the menu is not in the window.
// Bit: a small button with 0 or 1 on it, ItemState::checked tells which; the text of the control is its tool tip.

struct Control {
    int id;
    Kind kind;
    std::string text;
    Rect rect;
    Role role;
    std::vector<Menu> menu;                     // context menu
    bool expression = false;                    // Display: with a small line above the number, ItemState::expression
    bool stack = false;                         // Display: with three lines above the number, ItemState::list; never both
};

struct Page {
    std::string title;
    int width, height;
    std::vector<Control> controls;
};

struct ItemState {                              // of a control or a menu item
    bool enabled = true, visible = true, checked = false;
    std::string text;
    std::string expression;                     // Display: what has been typed; if it is too long, its end must be in sight
    std::vector<std::string> list;              // Combo, List; History: "expression\nresult", the first is small, the second large;
                                                // Display: "T\n0", a name for the left edge and a number for the right one
    int current = -1;                           // Combo: the chosen line
};
using State = std::map<int, ItemState>;         // a menu item uses only enabled and checked

struct Theme {                                  // how it looks is a matter of the window
    std::string key;                            // name in the settings file; "theme.key" is its title in shared/languages
    std::string name;                           // the title in English
};

struct KeyPress {
    int  key = 0;                               // CORE_KEY_* or 0
    char ch = 0;                                // the typed ASCII character; with Ctrl: the letter
    std::string letter;                         // a typed letter that is not ASCII, in capitals; without Ctrl
    bool ctrl = false;
    bool repeat = false;                        // the key is being held down
};

// From the window to the calculator
class Events {
public:
    virtual ~Events() = default;
    virtual void command(int id) = 0;           // a button or a menu item, also a standard copy or paste shortcut
    virtual bool key(const KeyPress &press) = 0;        // false: the calculator does not use this key
    virtual void choose(int list, int index) = 0;       // the user picked a line of a Combo or double-clicked one of History
    virtual void menuOpening() = 0;             // before a menu is shown
    virtual void closed(Form form) = 0;         // the user closed the window
};

// From the calculator to the window
class Window {
public:
    virtual ~Window() = default;
    virtual void setEvents(Events *events) = 0;
    virtual std::vector<Theme> themes() const = 0;                  // that this window has; at least one, the first is the usual one
    virtual void setTheme(const std::string &key) = 0;
    virtual void buildForm(Form form, const Page &page) = 0;        // create or replace the contents and show it
    virtual void closeStatistics() = 0;                             // without calling Events::closed
    virtual void activateForm(Form form) = 0;                       // bring it to the front
    virtual void focusKeys() = 0;                                   // typing goes to the calculator again, not to a list
    virtual void buildMenu(const std::vector<Menu> &menu) = 0;      // the menu bar
    virtual void showState(const State &state) = 0;
    virtual void flashButton(int id) = 0;                           // show it pressed for a moment
    virtual void showAbout(const std::string &name, const std::string &version, const std::string &text) = 0;
    virtual bool ask(const std::string &title, const std::string &text,
                     const std::string &yes, const std::string &no) = 0;    // true: the user chose yes
    virtual bool setScale(int /*percent*/) { return false; }        // false: it cannot change while the program runs, only by restart()
    virtual void restart() {}                                       // close the window as the user would and start the program again
    virtual std::string selectedText() const = 0;                   // with the mouse: a part of the number, or a result in the history
    virtual int selectedRow() const = 0;                            // of the statistics list; -1: none
};

class Clipboard {
public:
    virtual ~Clipboard() = default;
    virtual bool hasText() const = 0;
    virtual std::string text() const = 0;
    virtual void setText(const std::string &text) = 0;
};

class Settings {
public:
    virtual ~Settings() = default;
    virtual std::string value(const std::string &key) const = 0;    // empty: not saved yet
    virtual void setValue(const std::string &key, const std::string &value) = 0;
};

// Facts about the system the program runs on
struct System {
    std::string decimal, group;                 // separators in numbers
    std::string language;                       // of the interface of the system: "ru" or "ru_RU"
    std::string toolkit;                        // name and version, for the About window
};

} // namespace calc32
