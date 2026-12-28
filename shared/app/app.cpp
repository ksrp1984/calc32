#include "app.h"
#include "constants.h"
#include "layout.h"
#include "themes.h"
#include "calc_core.h"
#include <algorithm>
#include <cstdlib>

namespace calc32 {

static const char *const languageKeys[] = { "system", "ru", "en" };     // names in the settings file
static const int combos[Units::Count] = { IDC_COMBO_CATEGORY, IDC_COMBO_FROM, IDC_COMBO_TO };

static const struct { int idm, idc; } menuRadio[] = {
    { IDM_VIEW_HEX, IDC_RADIO_HEX }, { IDM_VIEW_DEC, IDC_RADIO_DEC }, { IDM_VIEW_OCT, IDC_RADIO_OCT },
    { IDM_VIEW_BIN, IDC_RADIO_BIN }, { IDM_VIEW_DEG, IDC_RADIO_DEG }, { IDM_VIEW_RAD, IDC_RADIO_RAD },
    { IDM_VIEW_GRAD, IDC_RADIO_GRAD }, { IDM_VIEW_QWORD, IDC_RADIO_QWORD }, { IDM_VIEW_DWORD, IDC_RADIO_DWORD },
    { IDM_VIEW_WORD, IDC_RADIO_WORD }, { IDM_VIEW_BYTE, IDC_RADIO_BYTE },
};

App::App(Window &window, Clipboard &clipboard, Settings &settings, System system)
    : m_window(window), m_clipboard(clipboard), m_settings(settings), m_system(std::move(system))
{
    m_window.setEvents(this);
}

App::~App() { m_window.setEvents(nullptr); }

void App::start()
{
    core_reset();
    core_set_locale(m_system.decimal.c_str(), m_system.group.c_str());
    const std::string layout = m_settings.value("layout"), grouping = m_settings.value("UseSep");
    core_set_layout(layout.empty() ? int(LAYOUT_STANDARD) : std::min(std::max(std::atoi(layout.c_str()), 0), 2));
    core_set_grouping(!grouping.empty() && grouping != "false" && grouping != "0");
    m_history = m_settings.value("history") == "true";
    m_expression = m_settings.value("expression") == "true";
    m_bits = m_settings.value("bits") == "true";
    m_scale = m_startScale = scaleFromKey(m_settings.value("scale"));
    m_theme = themeFromKey(m_settings.value("theme"));
    m_window.setTheme(themes[m_theme]);
    setLanguage(languageFromKey(m_settings.value("language")));
}

App::Language App::languageFromKey(const std::string &key)
{
    for (Language l : { Language::Russian, Language::English })
        if (key == languageKeys[int(l)]) return l;
    return Language::System;
}

bool App::has(int id) const
{
    return std::any_of(m_page.controls.begin(), m_page.controls.end(), [id](const Control &c) { return c.id == id; });
}

// ---------- mode, language, theme ----------

void App::setLayout(int layout)
{
    if (m_statistics) m_window.closeStatistics();
    m_statistics = false;
    core_set_layout(layout);
    if (layout == LAYOUT_CONVERSION) m_units.fill(m_russian);
    buildPage();
}

// Keeps the number, the mode and the open windows
void App::setLanguage(Language language)
{
    const bool statistics = m_statistics;
    if (statistics) m_window.closeStatistics();           // the collected numbers stay in core/
    m_statistics = false;

    m_language = language;
    m_russian = language == Language::System ? m_system.russian : language == Language::Russian;
    core_set_error_text(resourceText(IDS_MATH_ERROR, m_russian).c_str());
    if (core_layout() == LAYOUT_CONVERSION) m_units.translate(m_russian);
    buildPage();
    if (statistics) { openStatistics(); refresh(); }
    m_window.focusKeys();
}

void App::setTheme(int theme)
{
    m_theme = theme;
    m_window.setTheme(themes[theme]);
    m_settings.setValue("theme", themes[theme].key);
    refresh();
}

// Window libraries read their scale only at start, so the new scale needs a restart
void App::setScale(int scale)
{
    m_scale = scale;
    m_settings.setValue("scale", std::to_string(scales[scale]));
    refresh();
    if (scale == m_startScale) return;
    if (m_russian ? m_window.ask("Calc32", "Масштаб применится после перезапуска.\n"
                                           "Число на табло, память и статистика не сохранятся.", "Перезапустить сейчас", "Позже")
                  : m_window.ask("Calc32", "The new scale takes effect after a restart.\n"
                                           "The number, the memory and the statistics will not be kept.", "Restart now", "Later"))
        m_window.restart();
}

// The history panel, the expression line or the bits
void App::togglePart(bool &shown, const char *key)
{
    shown = !shown;
    m_settings.setValue(key, shown ? "true" : "false");
    buildPage();
}

// Creates the controls of the current mode; does not touch the calculation
void App::buildPage()
{
    m_page = mainPage(core_layout(), m_russian, m_history, m_expression, m_bits);
    m_window.buildForm(Form::Main, m_page);
    m_decimalMenu = core_checked(IDC_RADIO_DEC);
    m_window.buildMenu(menuBar(core_layout(), m_decimalMenu, m_russian));
    refresh();
}

// ---------- what is shown ----------

void App::refresh()
{
    const bool decimal = core_checked(IDC_RADIO_DEC);
    if (decimal != m_decimalMenu) m_window.buildMenu(menuBar(core_layout(), m_decimalMenu = decimal, m_russian));
    m_window.showState(state());
}

static std::vector<std::string> historyLines()
{
    std::vector<std::string> lines;
    for (int i = 0; i < core_history_count(); i++) {
        const int base = core_history_base(i);
        const std::string name = base == IDC_RADIO_HEX ? "Hex: " : base == IDC_RADIO_OCT ? "Oct: " : base == IDC_RADIO_BIN ? "Bin: " : "";
        lines.push_back(name + core_history_expression(i) + " =\n" + core_history_result(i));
    }
    return lines;
}

State App::state() const
{
    State s;
    unsigned long long bits = 0;
    const int bitCount = m_bits ? core_bits(&bits) : 0;
    for (const Control &c : m_page.controls) {
        if (c.id == IDC_STATIC) continue;
        ItemState &i = s[c.id];
        if (c.kind == Kind::Bit) {
            const int n = c.id - IDC_BIT_FIRST;
            i.enabled = n < bitCount;
            i.checked = bits >> n & 1;
            i.text = i.checked ? "1" : "0";
            continue;
        }
        i.enabled = core_enabled(c.id);
        i.visible = core_visible(c.id);
        i.checked = (c.kind == Kind::Radio || c.kind == Kind::Check) && core_checked(c.id);
        i.text = c.text;
    }
    auto setText = [&](int id, const std::string &text) { if (has(id)) s[id].text = text; };
    setText(IDC_TEXT_OUTPUT, core_display());
    if (m_expression) s[IDC_TEXT_OUTPUT].expression = core_expression();
    setText(IDC_TEXT_PARENT, core_paren());
    setText(IDC_TEXT_MEMORY, core_memory());
    setText(IDC_BUTTON_DOT,  m_system.decimal);
    if (m_history) {
        s[IDC_LIST_HISTORY].enabled = s[IDC_LIST_HISTORY].visible = s[IDC_BUTTON_CLEAR_HISTORY].visible = true;
        s[IDC_BUTTON_CLEAR_HISTORY].enabled = core_history_count() > 0;
        s[IDC_LIST_HISTORY].list = historyLines();
    }
    for (int i = 0; i < Units::Count; i++)
        if (has(combos[i])) { s[combos[i]].list = m_units.list(i).names; s[combos[i]].current = m_units.list(i).current; }

    s[IDM_EDIT_PASTE].enabled = m_canPaste;
    for (const auto &m : menuRadio) s[m.idm].checked = core_checked(m.idc);
    s[IDM_VIEW_STANDARD].checked   = core_layout() == LAYOUT_STANDARD;
    s[IDM_VIEW_SCIENTIFIC].checked = core_layout() == LAYOUT_SCIENTIFIC;
    s[IDM_VIEW_CONVERSION].checked = core_layout() == LAYOUT_CONVERSION;
    s[IDM_VIEW_GROUP].checked      = core_grouping();
    s[IDM_HISTORY].checked         = m_history;
    s[IDM_EXPRESSION].checked      = m_expression;
    s[IDM_BITS].checked            = m_bits;
    for (int i = 0; i < themeCount; i++) s[IDM_THEME_FIRST + i].checked = i == m_theme;
    for (int i = 0; i < constantCount; i++) s[IDM_CONSTANT_FIRST + i].enabled = core_enabled(IDC_BUTTON_PI);
    for (int i = 0; i < 3; i++)          s[IDM_LANGUAGE_FIRST + i].checked = i == int(m_language);
    for (int i = 0; i < scaleCount; i++)  s[IDM_SCALE_FIRST + i].checked = i == m_scale;

    if (m_statistics) {
        s[IDC_TEXT_NITEMS].text = "n=" + std::to_string(calc_stat_count());
        std::vector<std::string> &numbers = s[IDC_LIST_STAT].list;
        for (int i = 0; i < calc_stat_count(); i++) {
            char buf[300];
            core_stat_text(i, buf, sizeof(buf));
            numbers.push_back(buf);
        }
    }
    return s;
}

// The clipboard is asked only when it matters: that can be slow
void App::menuOpening()
{
    m_canPaste = m_clipboard.hasText();
    refresh();
}

// ---------- commands ----------

void App::command(int id)
{
    for (const auto &m : menuRadio)
        if (m.idm == id) id = m.idc;

    if (id >= IDM_THEME_FIRST && id < IDM_THEME_FIRST + themeCount) { setTheme(id - IDM_THEME_FIRST); return; }
    if (id >= IDM_SCALE_FIRST && id < IDM_SCALE_FIRST + scaleCount) { setScale(id - IDM_SCALE_FIRST); return; }
    if (id >= IDM_CONSTANT_FIRST && id < IDM_CONSTANT_FIRST + constantCount) {
        core_constant(constants[id - IDM_CONSTANT_FIRST].symbol, constants[id - IDM_CONSTANT_FIRST].value);
        refresh();
        return;
    }
    if (id >= IDM_LANGUAGE_FIRST && id < IDM_LANGUAGE_FIRST + 3) {
        m_settings.setValue("language", languageKeys[id - IDM_LANGUAGE_FIRST]);
        setLanguage(Language(id - IDM_LANGUAGE_FIRST));
        return;
    }
    switch (id) {
    case IDM_VIEW_STANDARD:   setLayout(LAYOUT_STANDARD);   return;
    case IDM_VIEW_SCIENTIFIC: setLayout(LAYOUT_SCIENTIFIC); return;
    case IDM_VIEW_CONVERSION: setLayout(LAYOUT_CONVERSION); return;
    case IDM_VIEW_GROUP:      core_set_grouping(!core_grouping()); break;
    case IDM_HISTORY:         togglePart(m_history, "history"); return;
    case IDM_EXPRESSION:      togglePart(m_expression, "expression"); return;
    case IDM_BITS:            togglePart(m_bits, "bits"); return;
    case IDC_BUTTON_CLEAR_HISTORY: core_history_clear(); break;
    case IDM_EDIT_COPY:       copy(); return;                       // keep the selection
    case IDM_EDIT_PASTE:      paste(); break;
    case IDM_HELP_ABOUT: {
        std::string text = aboutText(m_russian);
        text.replace(text.find("%1"), 2, m_system.toolkit);
        m_window.showAbout("Calc32", CALC_VERSION, text);
        return;
    }
    case IDC_BUTTON_CONVERT:
        core_convert(m_units.chosen(Units::Category), m_units.chosen(Units::From), m_units.chosen(Units::To));
        m_window.focusKeys();
        break;
    case IDC_BUTTON_STA:
        if (m_statistics) m_window.activateForm(Form::Statistics); else openStatistics();
        break;
    default:
        if (!statisticsCommand(id)) core_press(id);
    }
    refresh();
}

bool App::key(const KeyPress &press)
{
    const int ch = press.ch >= 'a' && press.ch <= 'z' ? press.ch - 'a' + 'A' : press.ch;
    if (press.ctrl && (ch == 'H' || ch == 'E' || ch == 'B')) {
        if (!press.repeat) command(ch == 'H' ? IDM_HISTORY : ch == 'E' ? IDM_EXPRESSION : IDM_BITS);
        return true;
    }
    const int id = core_key(press.ctrl ? 0 : ch, press.key, press.ctrl ? ch : 0,
        [](int idc, void *self) { return int(static_cast<const App *>(self)->has(idc)); }, this);
    if (!id) return false;

    const bool repeatable = (!press.ctrl && ch >= '0' && ch <= '9') || press.key == CORE_KEY_BACK;
    if (press.repeat && !repeatable) return true;
    if (core_enabled(id)) m_window.flashButton(id);
    command(id);
    return true;
}

// The selected part of the number, or the whole number if nothing is selected
void App::copy()
{
    std::string s = m_window.selectedText();
    if (s.empty() || s == core_display()) {
        char buf[1100];
        core_copy_text(buf, sizeof(buf));                           // without the trailing separator
        s = buf;
    }
    m_clipboard.setText(s);
}

// Without the spaces around the number, no-break ones included
void App::paste()
{
    std::string s = m_clipboard.text();
    for (bool again = true; again; ) {
        again = false;
        for (const std::string space : { " ", "\t", "\r", "\n", "\v", "\f", "\xC2\xA0", "\xE2\x80\xAF" }) {
            const size_t n = space.size();
            if (s.compare(0, n, space) == 0) { s.erase(0, n); again = true; }
            if (s.size() >= n && s.compare(s.size() - n, n, space) == 0) { s.erase(s.size() - n); again = true; }
        }
    }
    core_paste(s.c_str());
}

void App::choose(int combo, int index)
{
    if (combo == IDC_LIST_HISTORY) { core_history_load(index); refresh(); return; }
    const int n = int(std::find(combos, combos + Units::Count, combo) - combos);
    if (n == Units::Count || !has(combo)) return;
    m_units.choose(n, index);
    refresh();
    if (n == Units::Category) m_window.focusKeys();
}

// ---------- statistics ----------

void App::openStatistics()
{
    m_statistics = true;
    core_stat_open(1);
    m_window.buildForm(Form::Statistics, statisticsPage(m_russian));
}

bool App::statisticsCommand(int id)
{
    const int row = m_statistics ? m_window.selectedRow() : -1;
    switch (id) {
    case IDC_BUTTON_RET:  m_window.activateForm(Form::Main); m_window.focusKeys(); return true;
    case IDC_BUTTON_LOAD: core_stat_load(row < 0 ? calc_stat_count() : row); return true;
    case IDC_BUTTON_CD:   if (row >= 0) core_stat_delete(row); return true;
    case IDC_BUTTON_CAD:  core_stat_clear(); return true;
    default: return false;
    }
}

void App::closed(Form form)
{
    if (form == Form::Statistics) {
        m_statistics = false;
        core_stat_open(0);
        refresh();
    } else {
        m_settings.setValue("layout", std::to_string(core_layout()));
        m_settings.setValue("UseSep", core_grouping() ? "true" : "false");
    }
}

} // namespace calc32
