#include "layout.h"
#include "constants.h"
#include "calc_core.h"
#include <algorithm>
#include <cmath>

namespace {
using calc32::Language;
enum ItemKind { BUTTON, RADIO, CHECK, GROUP, LTEXT, CTEXT, RTEXT, COMBO, LIST };
struct Item     { ItemKind kind; int id; const char *text; int x, y, w, h; };
struct Dialog   { const Item *items; int count; int w, h; };
#include "resources.inc"

// Win32 dialog units for the "MS Shell Dlg" 8pt font: 4 x 8 units = 6 x 13 pixels
// Everything is 10% larger: Linux fonts are wider than Tahoma, which the layout was made for
const double SCALE = 1.1;
int dx(int v) { return int(std::lround(v * SCALE * 6 / 4.0)); }
int dy(int v) { return int(std::lround(v * SCALE * 13 / 8.0)); }
// The display is taller than in ReactOS: everything below is shifted down
const int DISPLAY_EXTRA = 15;
const int HISTORY_WIDTH = 288;                                      // 32 digits, the sign and an exponent fit on one line
const int HISTORY_GAP = 4;                                          // about as between two buttons
const int EXPRESSION_HEIGHT = 16;
const int STACK_HEIGHT = 55;                                        // three lines

calc32::Role role(int id)
{
    using calc32::Role;
    switch (id) {
    case IDC_BUTTON_0: case IDC_BUTTON_1: case IDC_BUTTON_2: case IDC_BUTTON_3: case IDC_BUTTON_4: case IDC_BUTTON_5: case IDC_BUTTON_6:
    case IDC_BUTTON_7: case IDC_BUTTON_8: case IDC_BUTTON_9: case IDC_BUTTON_A: case IDC_BUTTON_B: case IDC_BUTTON_C: case IDC_BUTTON_D:
    case IDC_BUTTON_E: case IDC_BUTTON_F: case IDC_BUTTON_DOT: case IDC_BUTTON_SIGN:
        return Role::Digit;
    case IDC_BUTTON_ADD: case IDC_BUTTON_SUB: case IDC_BUTTON_MULT: case IDC_BUTTON_DIV: case IDC_BUTTON_MOD: case IDC_BUTTON_AND:
    case IDC_BUTTON_OR: case IDC_BUTTON_XOR: case IDC_BUTTON_LSH: case IDC_BUTTON_NOT: case IDC_BUTTON_INT:
        return Role::Operator;
    case IDC_BUTTON_EQU:
        return Role::Equals;
    case IDC_BUTTON_MC: case IDC_BUTTON_MR: case IDC_BUTTON_MS: case IDC_BUTTON_MP:
        return Role::Memory;
    case IDC_BUTTON_BACK: case IDC_BUTTON_CE: case IDC_BUTTON_CANC:
        return Role::Clear;
    case IDC_BUTTON_STA: case IDC_BUTTON_AVE: case IDC_BUTTON_SUM: case IDC_BUTTON_S: case IDC_BUTTON_DAT:
        return Role::Statistics;
    case IDC_BUTTON_SQRT: case IDC_BUTTON_PERCENT: case IDC_BUTTON_PI:
        return Role::Simple;
    case IDC_BUTTON_RX:                                             // among sin and ln it is one of them
        return core_layout() == LAYOUT_SCIENTIFIC || core_layout() == LAYOUT_RPN ? Role::Function : Role::Simple;
    case IDC_BUTTON_SIN: case IDC_BUTTON_COS: case IDC_BUTTON_TAN: case IDC_BUTTON_LN: case IDC_BUTTON_LOG: case IDC_BUTTON_DMS:
    case IDC_BUTTON_FE: case IDC_BUTTON_EXP: case IDC_BUTTON_XeY: case IDC_BUTTON_Xe2: case IDC_BUTTON_Xe3: case IDC_BUTTON_NF:
    case IDC_BUTTON_LEFTPAR: case IDC_BUTTON_RIGHTPAR: case IDC_BUTTON_SWAP: case IDC_BUTTON_DROP:
        return Role::Function;
    default:
        return Role::Plain;
    }
}

// A GROUPBOX draws its frame below the top edge
calc32::Rect frameOf(const Item &group) { return { dx(group.x), dy(group.y) + dy(4), dx(group.w), dy(group.h) - dy(4) }; }

// Radio buttons and check boxes: in the middle of their frame, a bit further from its left side than in ReactOS. They extend to their right neighbour or to the frame
calc32::Rect markPlace(const Dialog &d, const Item &a)
{
    const int shift = 5;
    calc32::Rect frame {};
    int right = 0;
    for (int i = 0; i < d.count; i++) {
        const Item &b = d.items[i];
        const bool inside = b.kind == GROUP && a.x >= b.x && a.x < b.x + b.w && a.y >= b.y && a.y < b.y + b.h;
        if (inside) { frame = frameOf(b); right = dx(b.x + b.w - 1); }
    }
    for (int i = 0; i < d.count; i++) {
        const Item &b = d.items[i];
        const bool sameSet = core_visible(a.id) == core_visible(b.id);      // degrees and bytes replace each other
        if (b.kind == a.kind && b.y == a.y && b.x > a.x && sameSet) right = std::min(right, dx(b.x) + shift);
    }
    const int x = dx(a.x) + shift;
    return { x, frame.y + 5, right - x, frame.h - 10 };
}

calc32::Menu item(int id, const std::string &text, const char *shortcut = nullptr)
{
    const bool checkable = id != IDM_EDIT_COPY && id != IDM_EDIT_PASTE && id != IDM_HELP_ABOUT;
    return { id, shortcut ? text + "\t" + shortcut : text, checkable, false, {} };
}

calc32::Menu separator() { return { 0, "", false, false, {} }; }

std::vector<calc32::Menu> displayMenu(const Language &lang)
{
    return { item(IDM_EDIT_COPY, lang("menu.copy"), "Ctrl+C"), item(IDM_EDIT_PASTE, lang("menu.paste"), "Ctrl+V") };
}

calc32::Control control(const Dialog &d, const Item &i, const Language &lang)
{
    using calc32::Kind;
    calc32::Control c = { i.id, Kind::Label, lang(i.text), { dx(i.x), dy(i.y), dx(i.w), dy(i.h) }, calc32::Role::Plain, {} };
    switch (i.kind) {
    case BUTTON: c.kind = Kind::Button; c.role = role(i.id); break;
    case RADIO:  c.kind = Kind::Radio;  c.rect = markPlace(d, i); break;
    case CHECK:  c.kind = Kind::Check;  c.rect = markPlace(d, i); break;
    case GROUP:  c.kind = Kind::Frame;  c.rect = frameOf(i); break;
    case LTEXT:  c.rect.w = dx(140); c.rect.y -= 2; c.rect.h += 4; break;               // room for the font of a desktop
    case CTEXT:  c.kind = Kind::Indicator; break;
    case RTEXT:  c.kind = Kind::Display; c.menu = displayMenu(lang); break;
    case COMBO:  c.kind = Kind::Combo;  c.rect.h = dy(13); break;                       // the .rc height includes the open list
    case LIST:   c.kind = Kind::List;   break;
    }
    return c;
}

calc32::Page page(const Dialog &d, const std::string &title, const Language &lang)
{
    calc32::Page p = { title, dx(d.w), dy(d.h), {} };
    for (int i = 0; i < d.count; i++) p.controls.push_back(control(d, d.items[i], lang));
    return p;
}

// Exactly one of the items is checked
calc32::Menu choice(const std::string &title, int first, const std::vector<std::string> &names)
{
    calc32::Menu menu = { 0, title, false, true, {} };
    for (const std::string &name : names) menu.items.push_back(item(first + int(menu.items.size()), name));
    return menu;
}

calc32::Menu themeMenu(const Language &lang, const std::vector<calc32::Theme> &themes)
{
    std::vector<std::string> names;
    for (const calc32::Theme &t : themes) {
        const std::string key = "theme." + t.key, title = lang(key);
        names.push_back(title == key ? t.name : title);
    }
    return choice(lang("menu.theme"), calc32::IDM_THEME_FIRST, names);
}

calc32::Menu languageMenu(const Language &lang)
{
    std::vector<std::string> names = { lang("menu.system") };
    for (const Language &l : calc32::languages()) names.push_back(l("language"));   // each is named in itself, so that it can be found from any other
    return choice(lang("menu.language"), calc32::IDM_LANGUAGE_FIRST, names);
}

calc32::Menu scaleMenu(const Language &lang)
{
    std::vector<std::string> names;
    for (int scale : calc32::scales) names.push_back(std::to_string(scale) + "%");
    return choice(lang("menu.scale"), calc32::IDM_SCALE_FIRST, names);
}
} // namespace

namespace calc32 {

int scaleFromKey(const std::string &key)
{
    for (int i = 0; i < scaleCount; i++)
        if (key == std::to_string(scales[i])) return i;
    return 0;
}

// The bits: between the display and everything else, which moves down; the highest one first, with a small space after four of them, which are one digit in Hex.
// To the right of every byte is the number of its lowest bit
static void addBits(Page &p, const Language &lang)
{
    const int left = 8, w = 13, h = 16, space = 3, number = 17, step = h + 2, byte = 8 * w + space + number;
    const int inRow = p.width >= 2 * left + 4 * byte ? 4 : 2;       // bytes
    const int apart = (p.width - 2 * left - inRow * byte) / (inRow - 1), down = 8 / inRow * step + 4;
    int top = 0;
    for (Control &c : p.controls)
        if (c.kind == Kind::Display) top = c.rect.y + c.rect.h + 6;
        else                         c.rect.y += down;
    for (int n = 63; n >= 0; n--) {
        const int before = 63 - n, y = top + before / 8 / inRow * step;
        const int x = left + before / 8 % inRow * (byte + apart) + before % 8 * w + (before % 8 < 4 ? 0 : space);
        const std::string tip = lang("bit") + " " + std::to_string(n) + " = " + std::to_string(1ULL << n);
        p.controls.push_back({ IDC_BIT_FIRST + n, Kind::Bit, tip, { x, y, w, h }, Role::Plain, {} });
        if (n % 8 == 0)
            p.controls.push_back({ IDC_STATIC, Kind::Label, std::to_string(n), { x + w + 3, y, number - 3, h }, Role::BitNumber, {} });
    }
    p.height += down;
}

// The history: to the right of everything else, which stays where it was
static void addHistory(Page &p, const Language &lang)
{
    const auto display = std::find_if(p.controls.begin(), p.controls.end(), [](const Control &c) { return c.kind == Kind::Display; });
    int bottom = 0, right = 0;                                      // of the buttons and the display
    for (const Control &c : p.controls) {
        if (c.kind == Kind::Button) bottom = std::max(bottom, c.rect.y + c.rect.h);
        if (c.kind == Kind::Button || c.kind == Kind::Display) right = std::max(right, c.rect.x + c.rect.w);
    }
    const int x = right + HISTORY_GAP, y = display->rect.y, w = HISTORY_WIDTH, broom = 22, bar = 18;
    p.controls.push_back({ IDC_LIST_HISTORY, Kind::History, "", { x, y, w, bottom - y }, Role::Plain, { displayMenu(lang).front() } });       // Copy
    p.controls.push_back({ IDC_BUTTON_CLEAR_HISTORY, Kind::Broom, lang("history.clear"),
                           { x + w - bar - broom, bottom - broom - 2, broom, broom }, Role::Plain, {} });
    p.width = x + w + display->rect.x;                              // the same margin as on the left
}

// The scientific page for reverse Polish notation: no parentheses, and in the place of their number is %, which that page does not have
static Page rpnPage(const Language &lang)
{
    Page p = page(dialogs[LAYOUT_SCIENTIFIC], "", lang);
    for (Control &c : p.controls) switch (c.id) {
    case IDC_BUTTON_EQU:      c.text = "Enter"; break;
    case IDC_BUTTON_XeY:      c.text = "y^x"; break;
    case IDC_BUTTON_LEFTPAR:  c.id = IDC_BUTTON_SWAP; c.text = "Swap"; break;
    case IDC_BUTTON_RIGHTPAR: c.id = IDC_BUTTON_DROP; c.text = "Drop"; break;
    case IDC_TEXT_PARENT:     c = { IDC_BUTTON_PERCENT, Kind::Button, "%", { c.rect.x, c.rect.y, dx(21), dy(18) }, Role::Operator, {} }; break;
    case IDC_TEXT_OUTPUT:     c.stack = true; break;
    }
    return p;
}

Page mainPage(int layout, const Language &lang, bool history, bool expression, bool bits)
{
    const bool rpn = layout == LAYOUT_RPN;
    Page p = rpn ? rpnPage(lang) : page(dialogs[layout], "", lang);
    p.title = "Calc32";
    if (rpn) expression = false;                                    // the history has it, and the numbers should be close together
    const int extra = DISPLAY_EXTRA + (rpn ? STACK_HEIGHT : expression ? EXPRESSION_HEIGHT : 0);
    p.height += extra;
    for (Control &c : p.controls) {
        (c.kind == Kind::Display ? c.rect.h : c.rect.y) += extra;
        c.expression = c.kind == Kind::Display && expression;
    }
    if (bits) addBits(p, lang);
    if (history) addHistory(p, lang);
    return p;
}

Page statisticsPage(const Language &lang) { return page(statistics, lang("statistics"), lang); }

static Menu constantsMenu(const Language &lang)
{
    Menu menu { 0, lang("menu.constants"), false, false, {} };
    for (int i = 0; i < constantCount; i++) {
        const Constant &c = constants[i];
        if (!c.symbol) menu.items.push_back({ 0, lang(c.name), false, false, {} });
        else           menu.items.back().items.push_back({ IDM_CONSTANT_FIRST + i, lang(c.name) + " (" + c.symbol + ")", false, false, {} });
    }
    return menu;
}

std::vector<Menu> menuBar(int layout, bool decimal, const Language &lang, const std::vector<Theme> &themes)
{
    const bool scientific = layout == LAYOUT_SCIENTIFIC || layout == LAYOUT_RPN;
    std::vector<Menu> view = { item(IDM_VIEW_STANDARD, lang("menu.standard")), item(IDM_VIEW_SCIENTIFIC, lang("menu.scientific")),
                               item(IDM_VIEW_RPN, lang("menu.rpn")), item(IDM_VIEW_CONVERSION, lang("menu.conversion")), separator() };
    auto add = [&view](const std::vector<Menu> &items) { view.insert(view.end(), items.begin(), items.end()); view.push_back(separator()); };
    if (scientific)
        add({ item(IDM_VIEW_HEX, lang("menu.hex"), "F5"), item(IDM_VIEW_DEC, lang("menu.dec"), "F6"),
              item(IDM_VIEW_OCT, lang("menu.oct"), "F7"), item(IDM_VIEW_BIN, lang("menu.bin"), "F8") });
    if (scientific && decimal)
        add({ item(IDM_VIEW_DEG, lang("menu.degrees"), "F2"), item(IDM_VIEW_RAD, lang("menu.radians"), "F3"),
              item(IDM_VIEW_GRAD, lang("menu.gradians"), "F4") });
    if (scientific && !decimal)
        add({ item(IDM_VIEW_QWORD, lang("menu.qword"), "F12"), item(IDM_VIEW_DWORD, lang("menu.dword"), "F2"),
              item(IDM_VIEW_WORD, lang("menu.word"), "F3"), item(IDM_VIEW_BYTE, lang("menu.byte"), "F4") });
    view.push_back(item(IDM_VIEW_GROUP, lang("menu.group")));

    std::vector<Menu> bar = { { 0, lang("menu.edit"), false, false, displayMenu(lang) }, { 0, lang("menu.view"), false, false, view } };
    if (scientific) bar.push_back(constantsMenu(lang));             // like the pi button; the other windows are too narrow
    // Not in View: that menu is almost as tall as the window. Wayland moves a menu that does not fit on the screen,
    // and Qt then loses the mouse
    bar.push_back({ 0, lang("menu.options"), false, false,
                    { themeMenu(lang, themes), languageMenu(lang), scaleMenu(lang), separator(), item(IDM_HISTORY, lang("menu.history"), "Ctrl+H"),
                      item(IDM_EXPRESSION, lang("menu.expression"), "Ctrl+E"), item(IDM_BITS, lang("menu.bits"), "Ctrl+B") } });
    bar.push_back({ 0, lang("menu.help"), false, false, { item(IDM_HELP_ABOUT, lang("menu.about")) } });
    return bar;
}

std::string unitName(int ids, const Language &lang)
{
    for (const auto &u : unitNames)
        if (u.id == ids) return lang(u.key);
    return {};
}

std::string aboutText(const Language &lang, const std::string &toolkit)
{
    return lang("about.1") + "\n\n" + lang("about.2") + "\n" + lang("about.3") + "\n" + lang("about.4") + " " + toolkit + ".\n\n" + lang("about.5");
}

} // namespace calc32
