#include "app.h"
#include "constants.h"
#include "layout.h"
#include "calc_core.h"
#include <algorithm>
#include <cstdlib>

namespace calc32 {

static const int combos[Units::Count] = { IDC_COMBO_CATEGORY, IDC_COMBO_FROM, IDC_COMBO_TO };

static const struct { int idm, idc; } menuRadio[] = {
    { IDM_VIEW_HEX, IDC_RADIO_HEX }, { IDM_VIEW_DEC, IDC_RADIO_DEC }, { IDM_VIEW_OCT, IDC_RADIO_OCT },
    { IDM_VIEW_BIN, IDC_RADIO_BIN }, { IDM_VIEW_DEG, IDC_RADIO_DEG }, { IDM_VIEW_RAD, IDC_RADIO_RAD },
    { IDM_VIEW_GRAD, IDC_RADIO_GRAD }, { IDM_VIEW_QWORD, IDC_RADIO_QWORD }, { IDM_VIEW_DWORD, IDC_RADIO_DWORD },
    { IDM_VIEW_WORD, IDC_RADIO_WORD }, { IDM_VIEW_BYTE, IDC_RADIO_BYTE },
};

App::App(Window &window, Clipboard &clipboard, Settings &settings, System system)
    : m_window(window), m_clipboard(clipboard), m_settings(settings), m_system(std::move(system)), m_lang(findLanguage("en"))
{
    m_window.setEvents(this);
}

App::~App() { m_window.setEvents(nullptr); }

void App::start()
{
    core_reset();
    core_set_locale(m_system.decimal.c_str(), m_system.group.c_str());
    const std::string layout = m_settings.value("layout"), grouping = m_settings.value("UseSep");
    core_set_layout(layout.empty() ? int(LAYOUT_STANDARD) : std::min(std::max(std::atoi(layout.c_str()), 0), int(LAYOUT_RPN)));
    core_set_grouping(!grouping.empty() && grouping != "false" && grouping != "0");
    m_history = m_settings.value("history") == "true";
    m_expression = m_settings.value("expression") == "true";
    m_bits = m_settings.value("bits") == "true";
    m_scale = m_startScale = scaleFromKey(m_settings.value("scale"));
    const std::string theme = m_settings.value("theme");
    m_themes = m_window.themes();
    m_theme = 0;                                                    // unknown: the usual one
    for (size_t i = 0; i < m_themes.size(); i++) if (m_themes[i].key == theme) m_theme = int(i);
    m_window.setTheme(m_themes[size_t(m_theme)].key);
    const std::string language = m_settings.value("language");
    int chosen = 0;                                                 // unknown: as in the system
    for (size_t i = 0; i < languages().size(); i++) if (languages()[i].code() == language) chosen = int(i) + 1;
    setLanguage(chosen);
}

bool App::has(int id) const
{
    return std::any_of(m_page.controls.begin(), m_page.controls.end(), [id](const Control &c) { return c.id == id; });
}

int App::hasControl(int id, void *app) { return static_cast<const App *>(app)->has(id); }

// ---------- mode, language, theme ----------

void App::setLayout(int layout)
{
    if (m_statistics) m_window.closeStatistics();
    m_statistics = false;
    core_set_layout(layout);
    if (layout == LAYOUT_CONVERSION) m_units.fill(*m_lang);
    buildPage();
}

// Keeps the number, the mode and the open windows
void App::setLanguage(int language)
{
    const bool statistics = m_statistics;
    if (statistics) m_window.closeStatistics();           // the collected numbers stay in core/
    m_statistics = false;

    m_language = language;
    m_lang = language ? &languages()[size_t(language) - 1] : findLanguage(m_system.language);
    if (!m_lang) m_lang = findLanguage("en");
    core_set_error_text((*m_lang)("error").c_str());
    if (core_layout() == LAYOUT_CONVERSION) m_units.translate(*m_lang);
    buildPage();
    if (statistics) { openStatistics(); refresh(); }
    m_window.focusKeys();
}

void App::setTheme(int theme)
{
    m_theme = theme;
    const std::string &key = m_themes[size_t(theme)].key;
    m_window.setTheme(key);
    m_settings.setValue("theme", key);
    refresh();
}

// Some window libraries read their scale only at start; then the new scale needs a restart
void App::setScale(int scale)
{
    m_scale = scale;
    m_settings.setValue("scale", std::to_string(scales[scale]));
    refresh();
    if (m_window.setScale(scales[scale]) || scale == m_startScale) return;
    const Language &lang = *m_lang;
    if (m_window.ask("Calc32", lang("restart.question"), lang("restart.now"), lang("restart.later")))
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
    m_page = mainPage(core_layout(), *m_lang, m_history, m_expression, m_bits);
    m_window.buildForm(Form::Main, m_page);
    m_decimalMenu = core_checked(IDC_RADIO_DEC);
    m_window.buildMenu(menuBar(core_layout(), m_decimalMenu, *m_lang, m_themes));
    refresh();
}

// ---------- what is shown ----------

void App::refresh()
{
    const bool decimal = core_checked(IDC_RADIO_DEC);
    if (decimal != m_decimalMenu) m_window.buildMenu(menuBar(core_layout(), m_decimalMenu = decimal, *m_lang, m_themes));
    m_window.showState(state());
}

static std::vector<std::string> historyLines()
{
    std::vector<std::string> lines;
    for (int i = 0; i < core_history_count(); i++) {
        const int base = core_history_base(i);
        const std::string name = base == IDC_RADIO_HEX ? "Hex: " : base == IDC_RADIO_OCT ? "Oct: " : base == IDC_RADIO_BIN ? "Bin: " : "";
        lines.push_back(name + core_history_expression(i) + (core_history_rpn(i) ? "\n" : " =\n") + core_history_result(i));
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
    if (m_expression && core_layout() != LAYOUT_RPN) s[IDC_TEXT_OUTPUT].expression = core_expression();
    if (core_layout() == LAYOUT_RPN) s[IDC_TEXT_OUTPUT].list = { "T\n" + std::string(core_stack(2)), "Z\n" + std::string(core_stack(1)), "Y\n" + std::string(core_stack(0)) };
    setText(IDC_TEXT_PARENT, core_paren());
    setText(IDC_TEXT_MEMORY, core_memory());
    setText(IDC_BUTTON_DOT,  m_system.decimal);
    if (m_history) {
        s[IDC_BUTTON_CLEAR_HISTORY].enabled = core_history_count() > 0;
        s[IDC_LIST_HISTORY].list = historyLines();
    }
    for (int i = 0; i < Units::Count; i++)
        if (has(combos[i])) { s[combos[i]].list = m_units.list(i).names; s[combos[i]].current = m_units.list(i).current; }

    s[IDM_EDIT_PASTE].enabled = m_canPaste;
    for (const auto &m : menuRadio) s[m.idm].checked = core_checked(m.idc);
    s[IDM_VIEW_STANDARD].checked   = core_layout() == LAYOUT_STANDARD;
    s[IDM_VIEW_SCIENTIFIC].checked = core_layout() == LAYOUT_SCIENTIFIC;
    s[IDM_VIEW_RPN].checked        = core_layout() == LAYOUT_RPN;
    s[IDM_VIEW_CONVERSION].checked = core_layout() == LAYOUT_CONVERSION;
    s[IDM_VIEW_GROUP].checked      = core_grouping();
    s[IDM_HISTORY].checked         = m_history;
    s[IDM_EXPRESSION].checked      = m_expression;
    s[IDM_EXPRESSION].enabled      = core_layout() != LAYOUT_RPN;
    s[IDM_BITS].checked            = m_bits;
    for (int i = 0; i < int(m_themes.size()); i++) s[IDM_THEME_FIRST + i].checked = i == m_theme;
    for (int i = 0; i < constantCount; i++) s[IDM_CONSTANT_FIRST + i].enabled = core_enabled(IDC_BUTTON_PI);
    for (int i = 0; i <= int(languages().size()); i++) s[IDM_LANGUAGE_FIRST + i].checked = i == m_language;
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

    if (id >= IDM_THEME_FIRST && id < IDM_THEME_FIRST + int(m_themes.size())) { setTheme(id - IDM_THEME_FIRST); return; }
    if (id >= IDM_SCALE_FIRST && id < IDM_SCALE_FIRST + scaleCount) { setScale(id - IDM_SCALE_FIRST); return; }
    if (id >= IDM_CONSTANT_FIRST && id < IDM_CONSTANT_FIRST + constantCount) {
        core_constant(constants[id - IDM_CONSTANT_FIRST].symbol, constants[id - IDM_CONSTANT_FIRST].value);
        refresh();
        return;
    }
    if (id >= IDM_LANGUAGE_FIRST && id <= IDM_LANGUAGE_FIRST + int(languages().size())) {
        const int language = id - IDM_LANGUAGE_FIRST;
        m_settings.setValue("language", language ? languages()[size_t(language) - 1].code() : "system");
        setLanguage(language);
        return;
    }
    switch (id) {
    case IDM_VIEW_STANDARD:   setLayout(LAYOUT_STANDARD);   return;
    case IDM_VIEW_SCIENTIFIC: setLayout(LAYOUT_SCIENTIFIC); return;
    case IDM_VIEW_RPN:        setLayout(LAYOUT_RPN);        return;
    case IDM_VIEW_CONVERSION: setLayout(LAYOUT_CONVERSION); return;
    case IDM_VIEW_GROUP:      core_set_grouping(!core_grouping()); break;
    case IDM_HISTORY:         togglePart(m_history, "history"); return;
    case IDM_EXPRESSION:      togglePart(m_expression, "expression"); return;
    case IDM_BITS:            togglePart(m_bits, "bits"); return;
    case IDC_BUTTON_CLEAR_HISTORY: core_history_clear(); break;
    case IDM_EDIT_COPY:       copy(); return;                       // keep the selection
    case IDM_EDIT_PASTE:      core_paste(m_clipboard.text().c_str(), hasControl, this); break;
    case IDM_HELP_ABOUT:
        m_window.showAbout("Calc32", CALC_VERSION, aboutText(*m_lang, m_system.toolkit));
        return;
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
    int ch = press.ch >= 'a' && press.ch <= 'z' ? press.ch - 'a' + 'A' : press.ch;
    if (!press.letter.empty() && core_checked(IDC_RADIO_HEX)) ch = hexDigit(press.letter, *m_lang);
    if (press.ctrl && (ch == 'H' || ch == 'E' || ch == 'B')) {
        if (ch == 'E' && core_layout() == LAYOUT_RPN) return true;
        if (!press.repeat) command(ch == 'H' ? IDM_HISTORY : ch == 'E' ? IDM_EXPRESSION : IDM_BITS);
        return true;
    }
    const int id = core_key(press.ctrl ? 0 : ch, press.key, press.ctrl ? ch : 0, hasControl, this);
    if (!id) return false;

    const bool repeatable = (ch >= '0' && ch <= '9') || press.key == CORE_KEY_BACK;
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

void App::choose(int list, int index)
{
    if (list == IDC_LIST_HISTORY) core_history_load(index);
    else                          m_units.choose(int(std::find(combos, combos + Units::Count, list) - combos), index);
    refresh();
}

// ---------- statistics ----------

void App::openStatistics()
{
    m_statistics = true;
    core_stat_open(1);
    m_window.buildForm(Form::Statistics, statisticsPage(*m_lang));
}

bool App::statisticsCommand(int id)
{
    const int row = m_window.selectedRow();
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
