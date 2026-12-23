#include "mainwindow.h"
#include "theme.h"
#include <QtWidgets>
extern "C" {
#include "calc_core.h"
#include "conv_table.h"
}

enum ItemKind { BUTTON, RADIO, CHECK, GROUP, LTEXT, CTEXT, RTEXT, COMBO, LIST };
enum MenuKind { MENU_POPUP, MENU_ITEM, MENU_SEP };
struct Item     { ItemKind kind; int id; const char *text; int x, y, w, h; };
struct MenuItem { MenuKind kind; const char *text; int id; };
struct Str      { int id; const char *text; };
struct Dialog   { const Item *items; int count; int w, h; const char *caption; };
struct Lang {
    Dialog layout[3];                           // same order as LAYOUT_*
    Dialog stat;
    const MenuItem *menuDec;  int menuDecCount;
    const MenuItem *menuInt;  int menuIntCount;
    const MenuItem *menuStd;  int menuStdCount;
    const Str *strings;       int stringCount;
};
#include "resources.inc"

// Win32 dialog units for the "MS Shell Dlg" 8pt font: 4 x 8 units = 6 x 13 pixels
// Everything is 10% larger: Linux fonts are wider than Tahoma, which the layout was made for
static const double SCALE = 1.1;
static int dx(int v) { return qRound(v * SCALE * 6 / 4.0); }
static int dy(int v) { return qRound(v * SCALE * 13 / 8.0); }
// The display is taller and its font larger than in ReactOS: everything below is shifted down
static const int DISPLAY_EXTRA = 15, DISPLAY_FONT = 19, DISPLAY_FONT_MIN = 6;
static QRect dlu(const Item &i) { return QRect(dx(i.x), dy(i.y), dx(i.w), dy(i.h)); }

void applyLocale(const QLocale &locale)
{
    core_set_locale(QString(locale.decimalPoint()).toUtf8().constData(),
                    QString(locale.groupSeparator()).toUtf8().constData());
}

static const struct { Language language; const char *key; } languageKeys[] = {
    { Language::System, "system" }, { Language::Russian, "ru" }, { Language::English, "en" },
};

Language languageFromKey(const QString &key)
{
    for (const auto &l : languageKeys)
        if (key == QLatin1String(l.key)) return l.language;
    return Language::System;
}

QString languageKey(Language language)
{
    return QString::fromLatin1(languageKeys[int(language)].key);
}

bool isRussian(Language language)
{
    if (language == Language::System) return QLocale::system().language() == QLocale::Russian;
    return language == Language::Russian;
}

MainWindow::MainWindow(bool russian, QWidget *parent)
    : QMainWindow(parent), m_lang(russian ? &lang_ru : &lang_en)
{
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    core_set_error_text(text(IDS_MATH_ERROR).toUtf8().constData());
    setFocusPolicy(Qt::StrongFocus);
    setLayoutMode(core_layout());
}

MainWindow::~MainWindow() = default;

QString MainWindow::text(int ids) const
{
    for (int i = 0; i < m_lang->stringCount; i++)
        if (m_lang->strings[i].id == ids) return QString::fromUtf8(m_lang->strings[i].text);
    return QString();
}

QDialog *MainWindow::statDialog() const { return m_stat; }

QWidget *MainWindow::createControl(const Item &it, QWidget *parent)
{
    const QString t = QString::fromUtf8(it.text).replace(QLatin1Char('&'), QLatin1String("&&"));
    QWidget *w = nullptr;

    switch (it.kind) {
    case BUTTON: {
        auto *b = new QPushButton(t, parent);
        b->setAutoDefault(false);
        b->setProperty("role", buttonRole(core_color(it.id)));
        w = b;
        break;
    }
    case RADIO: { auto *r = new QRadioButton(t, parent); r->setAutoExclusive(false); w = r; break; }
    case CHECK: w = new QCheckBox(t, parent); break;
    case COMBO: { auto *c = new QComboBox(parent); c->setMaxVisibleItems(16); w = c; break; }
    case LIST:  w = new QListWidget(parent); break;
    case GROUP: {
        auto *f = new QFrame(parent);
        f->setFrameStyle(QFrame::Box | QFrame::Sunken);
        f->setGeometry(dlu(it).adjusted(0, dy(4), 0, 0));       // a GROUPBOX draws its frame below the top edge
        f->lower();
        return f;
    }
    default: {
        auto *l = new QLabel(t, parent);
        if (it.kind != LTEXT) l->setFrameStyle(QFrame::Panel | QFrame::Sunken);
        l->setAlignment((it.kind == RTEXT ? Qt::AlignRight : it.kind == CTEXT ? Qt::AlignHCenter : Qt::AlignLeft)
                        | Qt::AlignVCenter);
        if (it.id == IDC_TEXT_OUTPUT) { l->setAutoFillBackground(true); l->setBackgroundRole(QPalette::Base);
            l->setMargin(4);
            l->setTextInteractionFlags(Qt::TextSelectableByMouse);
            l->setCursor(Qt::IBeamCursor);
            l->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(l, &QWidget::customContextMenuRequested, this, &MainWindow::displayMenu);
            l->installEventFilter(this);
        }
        w = l;
    }
    }
    QRect r = dlu(it);
    if (it.kind == COMBO) r.setHeight(dy(13));                  // the .rc height includes the open list
    if (it.kind == LTEXT) r.setWidth(dx(140));
    w->setGeometry(r);
    if (it.kind != COMBO && it.kind != LIST) w->setFocusPolicy(Qt::NoFocus);
    w->setObjectName(QStringLiteral("id%1").arg(it.id));

    if (auto *b = qobject_cast<QAbstractButton *>(w)) {
        const int id = it.id;
        connect(b, &QAbstractButton::clicked, this, [this, id] { command(id); });
    }
    return w;
}

void MainWindow::setLayoutMode(int layout)
{
    delete m_stat;
    core_set_layout(layout);
    buildPage();
}

void MainWindow::setLanguage(Language language)
{
    static const int combos[] = { IDC_COMBO_CATEGORY, IDC_COMBO_FROM, IDC_COMBO_TO };
    const bool statistics = m_stat;
    int chosen[3] = {};

    for (int i = 0; i < 3; i++)
        if (auto *c = qobject_cast<QComboBox *>(control(combos[i]))) chosen[i] = c->currentData().toInt();
    delete m_stat;                                          // the collected numbers stay in core/

    m_lang = isRussian(language) ? &lang_ru : &lang_en;
    core_set_error_text(text(IDS_MATH_ERROR).toUtf8().constData());
    buildPage();

    for (int i = 0; i < 3; i++)                             // category first: it fills the other two
        if (auto *c = qobject_cast<QComboBox *>(control(combos[i]))) c->setCurrentIndex(c->findData(chosen[i]));
    if (statistics) { openStat(); refresh(); }
    setFocus();
}

// Creates the controls of the current mode; does not touch the calculation
void MainWindow::buildPage()
{
    const int layout = core_layout();
    const Dialog &d = m_lang->layout[layout];

    m_controls.clear();
    auto *page = new QWidget;
    for (int i = 0; i < d.count; i++) {
        QWidget *w = createControl(d.items[i], page);
        if (d.items[i].id == IDC_TEXT_OUTPUT) w->resize(w->width(), w->height() + DISPLAY_EXTRA);
        else                                  w->move(w->x(), w->y() + DISPLAY_EXTRA);
        if (d.items[i].id != IDC_STATIC) m_controls.insert(d.items[i].id, w);
    }
    // Radio buttons and check boxes extend to their right neighbour or to the group frame
    for (int i = 0; i < d.count; i++) {
        const Item &a = d.items[i];
        if (a.kind != RADIO && a.kind != CHECK) continue;
        int right = d.w;
        for (int k = 0; k < d.count; k++) {
            const Item &b = d.items[k];
            const bool inside = b.kind == GROUP && a.x >= b.x && a.x < b.x + b.w && a.y >= b.y && a.y < b.y + b.h;
            if (inside) right = qMin(right, b.x + b.w - 1);
            const bool sameSet = core_visible(a.id) == core_visible(b.id);  // degrees and bytes replace each other
            if (b.kind == a.kind && b.y == a.y && b.x > a.x && sameSet) right = qMin(right, b.x);
        }
        QWidget *w = control(a.id);
        w->setFixedWidth(dx(right) - w->x());
    }
    page->setFixedSize(dx(d.w), dy(d.h) + DISPLAY_EXTRA);
    setCentralWidget(page);                                 // deletes the old page
    setWindowTitle(QStringLiteral("Calc32"));

    m_menuBase = 0;
    if (layout == LAYOUT_CONVERSION) {
        fillCategories();
        connect(qobject_cast<QComboBox *>(control(IDC_COMBO_CATEGORY)),
                QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { fillUnits(); setFocus(); });
    }
    refresh();
    QWidget::layout()->setSizeConstraint(QLayout::SetFixedSize);
    setFocus();
}

void MainWindow::buildMenu()
{
    const MenuItem *m; int n;
    const bool dec = core_checked(IDC_RADIO_DEC);
    if (core_layout() != LAYOUT_SCIENTIFIC) { m = m_lang->menuStd; n = m_lang->menuStdCount; }
    else if (dec)                           { m = m_lang->menuDec; n = m_lang->menuDecCount; }
    else                                    { m = m_lang->menuInt; n = m_lang->menuIntCount; }

    menuBar()->clear();
    m_actions.clear();
    QMenu *menu = nullptr;
    for (int i = 0; i < n; i++) {
        if (m[i].kind == MENU_POPUP) {
            menu = menuBar()->addMenu(QString::fromUtf8(m[i].text));
            connect(menu, &QMenu::aboutToShow, this, [this] {
                if (QAction *a = m_actions.value(IDM_EDIT_PASTE))
                    a->setEnabled(!QGuiApplication::clipboard()->text().isEmpty());
            });
        } else if (m[i].kind == MENU_SEP) {
            menu->addSeparator();
        } else {
            const int id = m[i].id;
            if (id == IDM_HELP_HELP) { i++; continue; }     // there is no help file (skip its separator too)
            // The text after \t is shown on the right; the keys themselves are handled by keyPressEvent
            QAction *a = menu->addAction(QString::fromUtf8(m[i].text));
            // Queued call: the command may rebuild the menu it came from
            connect(a, &QAction::triggered, this, [this, id] { command(id); }, Qt::QueuedConnection);
            m_actions.insert(id, a);
            if (id == IDM_VIEW_GROUP) {
                addThemeMenu(menu);
                addLanguageMenu(menu);
            }
        }
    }
}

void MainWindow::addThemeMenu(QMenu *menu)
{
    const bool ru = m_lang == &lang_ru;
    QMenu *themes = menu->addMenu(ru ? QString::fromUtf8("&Тема") : QStringLiteral("&Theme"));
    auto *group = new QActionGroup(themes);
    for (Theme t : { Theme::Light, Theme::Dark, Theme::Classic }) {
        QAction *a = themes->addAction(themeTitle(t, ru));
        a->setCheckable(true);
        a->setChecked(t == currentTheme());
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, t] {
            applyTheme(t);
            QSettings().setValue(QStringLiteral("theme"), themeKey(t));
            refresh();
        }, Qt::QueuedConnection);
    }
}

void MainWindow::addLanguageMenu(QMenu *menu)
{
    const bool ru = m_lang == &lang_ru;
    const Language current = languageFromKey(QSettings().value(QStringLiteral("language")).toString());
    QMenu *languages = menu->addMenu(ru ? QString::fromUtf8("&Язык") : QStringLiteral("&Language"));
    auto *group = new QActionGroup(languages);
    // each language is named in itself, so that it can be found from any other
    const struct { Language language; QString title; } items[] = {
        { Language::System,  ru ? QString::fromUtf8("Как в системе") : QStringLiteral("Same as system") },
        { Language::Russian, QString::fromUtf8("Русский") },
        { Language::English, QStringLiteral("English") },
    };
    for (const auto &item : items) {
        QAction *a = languages->addAction(item.title);
        a->setCheckable(true);
        a->setChecked(item.language == current);
        group->addAction(a);
        const Language l = item.language;
        connect(a, &QAction::triggered, this, [this, l] {
            QSettings().setValue(QStringLiteral("language"), languageKey(l));
            setLanguage(l);
        }, Qt::QueuedConnection);
    }
}

static const struct { int idm, idc; } menuRadio[] = {
    { IDM_VIEW_HEX, IDC_RADIO_HEX }, { IDM_VIEW_DEC, IDC_RADIO_DEC }, { IDM_VIEW_OCT, IDC_RADIO_OCT },
    { IDM_VIEW_BIN, IDC_RADIO_BIN }, { IDM_VIEW_DEG, IDC_RADIO_DEG }, { IDM_VIEW_RAD, IDC_RADIO_RAD },
    { IDM_VIEW_GRAD, IDC_RADIO_GRAD }, { IDM_VIEW_QWORD, IDC_RADIO_QWORD }, { IDM_VIEW_DWORD, IDC_RADIO_DWORD },
    { IDM_VIEW_WORD, IDC_RADIO_WORD }, { IDM_VIEW_BYTE, IDC_RADIO_BYTE },
};

void MainWindow::command(int id)
{
    for (const auto &m : menuRadio)
        if (m.idm == id) id = m.idc;

    switch (id) {
    case IDM_VIEW_STANDARD:   setLayoutMode(LAYOUT_STANDARD);   return;
    case IDM_VIEW_SCIENTIFIC: setLayoutMode(LAYOUT_SCIENTIFIC); return;
    case IDM_VIEW_CONVERSION: setLayoutMode(LAYOUT_CONVERSION); return;
    case IDM_VIEW_GROUP:      core_set_grouping(!core_grouping()); break;
    case IDM_EDIT_COPY:
        copy();
        return;                                             // keep the selection
    case IDM_EDIT_PASTE:
        core_paste(QGuiApplication::clipboard()->text().trimmed().toUtf8().constData());
        break;
    case IDM_HELP_ABOUT:
        QMessageBox::about(this, QStringLiteral("Calc32"), (m_lang == &lang_ru
            ? QStringLiteral("<b>Calc32</b> %1<br>Классический калькулятор в стиле Windows XP<br><br>"
                             "Основан на ReactOS Calc, © Carlo Bramini.<br>"
                             "Точная арифметика: Ratpack, © Microsoft, лицензия MIT.<br>"
                             "Лицензия GNU LGPL 2.1 или новее. Qt %2.<br><br>"
                             "Не связан с Microsoft и ReactOS и не одобрен ими.")
            : QStringLiteral("<b>Calc32</b> %1<br>Classic calculator in the style of Windows XP<br><br>"
                             "Based on ReactOS Calc, © Carlo Bramini.<br>"
                             "Arithmetic: Ratpack, © Microsoft, MIT License.<br>"
                             "GNU LGPL 2.1 or later. Qt %2.<br><br>"
                             "Not affiliated with or endorsed by Microsoft or ReactOS."))
            .arg(QStringLiteral(CALC_VERSION), QLatin1String(qVersion())));
        return;
    case IDC_BUTTON_CONVERT:  convert(); break;
    case IDC_BUTTON_STA:      openStat(); break;
    default:                  core_press(id); break;
    }
    refresh();
}

// The selected part of the number, or the whole number if nothing is selected
void MainWindow::copy()
{
    auto *lcd = qobject_cast<QLabel *>(control(IDC_TEXT_OUTPUT));
    QString s = lcd->selectedText();
    if (s.isEmpty() || s == lcd->text()) {
        char buf[1100];
        core_copy_text(buf, sizeof(buf));                   // without the trailing separator
        s = QString::fromUtf8(buf);
    }
    QGuiApplication::clipboard()->setText(s);
}

void MainWindow::displayMenu(const QPoint &pos)
{
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (int id : { IDM_EDIT_COPY, IDM_EDIT_PASTE }) {
        QAction *a = menu->addAction(m_actions.value(id)->text());
        connect(a, &QAction::triggered, this, [this, id] { command(id); });
        if (id == IDM_EDIT_PASTE) a->setEnabled(!QGuiApplication::clipboard()->text().isEmpty());
    }
    menu->popup(control(IDC_TEXT_OUTPUT)->mapToGlobal(pos));
}

bool MainWindow::eventFilter(QObject *o, QEvent *e)
{
    // a double click selects the whole number, not just the part before the separator
    if (e->type() == QEvent::MouseButtonDblClick && o == control(IDC_TEXT_OUTPUT)) {
        auto *lcd = static_cast<QLabel *>(o);
        lcd->setSelection(0, int(lcd->text().size()));
        return true;
    }
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::setDisplay(const QString &text)
{
    auto *lcd = qobject_cast<QLabel *>(control(IDC_TEXT_OUTPUT));
    if (lcd->text() == text) return;                        // do not lose the selection
    lcd->setText(text);
    lcd->setSelection(0, 0);                                // the old selection does not apply to the new number

    // long numbers do not fit: shrink the font
    QFont f = font();
    for (int px = DISPLAY_FONT; px >= DISPLAY_FONT_MIN; px--) {
        f.setPixelSize(px);
        if (QFontMetrics(f).horizontalAdvance(text) <= lcd->contentsRect().width() - 2 * lcd->margin() - 2) break;
    }
    lcd->setFont(f);
}

void MainWindow::refresh()
{
    const int base = core_checked(IDC_RADIO_DEC) ? 1 : 2;
    if (m_menuBase != base) { buildMenu(); m_menuBase = base; }

    for (auto it = m_controls.cbegin(); it != m_controls.cend(); ++it) {
        it.value()->setEnabled(core_enabled(it.key()));
        it.value()->setVisible(core_visible(it.key()));
        auto *b = qobject_cast<QAbstractButton *>(it.value());
        if (b && b->isCheckable()) b->setChecked(core_checked(it.key()));
    }
    auto set = [this](int id, const char *s) {
        if (auto *l = qobject_cast<QLabel *>(control(id))) l->setText(QString::fromUtf8(s));
    };
    set(IDC_TEXT_PARENT, core_paren());
    set(IDC_TEXT_MEMORY, core_memory());
    setDisplay(QString::fromUtf8(core_display()));

    if (auto *dot = qobject_cast<QAbstractButton *>(control(IDC_BUTTON_DOT)))
        dot->setText(QString(locale().decimalPoint()));

    auto check = [this](int idm, bool on) {
        if (QAction *a = m_actions.value(idm)) { a->setCheckable(true); a->setChecked(on); }
    };
    for (const auto &m : menuRadio) check(m.idm, core_checked(m.idc));
    check(IDM_VIEW_STANDARD,   core_layout() == LAYOUT_STANDARD);
    check(IDM_VIEW_SCIENTIFIC, core_layout() == LAYOUT_SCIENTIFIC);
    check(IDM_VIEW_CONVERSION, core_layout() == LAYOUT_CONVERSION);
    check(IDM_VIEW_GROUP,      core_grouping());
    refreshStat();
}

// ---------- keyboard ----------

void MainWindow::keyPressEvent(QKeyEvent *e)
{
    const int k = e->key();
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    if (e->modifiers() & (Qt::AltModifier | Qt::MetaModifier)) { QMainWindow::keyPressEvent(e); return; }

    if (e->matches(QKeySequence::Copy))  { command(IDM_EDIT_COPY);  return; }
    if (e->matches(QKeySequence::Paste)) { command(IDM_EDIT_PASTE); return; }

    int ch = 0, vk = 0, letter = 0;
    switch (k) {
    case Qt::Key_Return: case Qt::Key_Enter: vk = 0x0D; break;
    case Qt::Key_Escape:    vk = 0x1B; break;
    case Qt::Key_Backspace: vk = 0x08; break;
    case Qt::Key_Delete:    vk = 0x2E; break;
    case Qt::Key_Insert:    vk = 0x2D; break;
    default:
        if (k >= Qt::Key_F2 && k <= Qt::Key_F12) vk = 0x71 + (k - Qt::Key_F2);
        else if (ctrl && k >= Qt::Key_A && k <= Qt::Key_Z) letter = 'A' + (k - Qt::Key_A);
        else if (!ctrl && e->text().size() == 1 && e->text().at(0).unicode() < 128)
            ch = e->text().at(0).toUpper().toLatin1();
    }
    const int id = core_key(ch, vk, letter,
        [](int idc, void *self) { return int(static_cast<MainWindow *>(self)->control(idc) != nullptr); }, this);
    if (!id) { QMainWindow::keyPressEvent(e); return; }

    const bool repeatable = (ch >= '0' && ch <= '9') || vk == 0x08;
    if (e->isAutoRepeat() && !repeatable) return;

    // show the on-screen button as pressed
    if (auto *b = qobject_cast<QPushButton *>(control(id))) {
        if (b->isEnabled()) {
            b->setDown(true);
            QTimer::singleShot(100, b, [b] { b->setDown(false); });
        }
    }
    command(id);
}

// ---------- unit conversion ----------

void MainWindow::fillCategories()
{
    auto *c = qobject_cast<QComboBox *>(control(IDC_COMBO_CATEGORY));
    for (unsigned i = 0; i < conv_table_len; i++) c->addItem(text(int(conv_table[i].category)), int(i));
    c->model()->sort(0);
    c->setCurrentIndex(0);
    fillUnits();
}

void MainWindow::fillUnits()
{
    const int cat = qobject_cast<QComboBox *>(control(IDC_COMBO_CATEGORY))->currentData().toInt();
    for (int id : { IDC_COMBO_FROM, IDC_COMBO_TO }) {
        auto *c = qobject_cast<QComboBox *>(control(id));
        c->clear();
        for (int i = 0; conv_table[cat].items[i].unit; i++)
            c->addItem(text(int(conv_table[cat].items[i].unit)), i);
        c->model()->sort(0);
        c->setCurrentIndex(0);
    }
}

void MainWindow::convert()
{
    auto data = [this](int id) { return qobject_cast<QComboBox *>(control(id))->currentData().toInt(); };
    core_convert(data(IDC_COMBO_CATEGORY), data(IDC_COMBO_FROM), data(IDC_COMBO_TO));
    setFocus();
}

// ---------- statistics ----------

void MainWindow::openStat()
{
    if (m_stat) { m_stat->raise(); return; }
    m_stat = new QDialog(this, Qt::Tool);
    m_stat->setAttribute(Qt::WA_DeleteOnClose);
    m_stat->setWindowTitle(QString::fromUtf8(m_lang->stat.caption));
    m_stat->setFixedSize(dx(m_lang->stat.w), dy(m_lang->stat.h));
    for (int i = 0; i < m_lang->stat.count; i++) {
        const Item &it = m_lang->stat.items[i];
        QWidget *w = createControl(it, m_stat);
        if (it.kind == LIST) {
            m_statList = qobject_cast<QListWidget *>(w);
            connect(m_statList, &QListWidget::itemDoubleClicked, this, [this] { statCommand(IDC_BUTTON_LOAD); });
        }
        if (it.id == IDC_TEXT_NITEMS) m_statCount = qobject_cast<QLabel *>(w);
        if (auto *b = qobject_cast<QAbstractButton *>(w)) {
            const int id = it.id;
            b->disconnect();
            connect(b, &QAbstractButton::clicked, this, [this, id] { statCommand(id); });
        }
    }
    connect(m_stat, &QDialog::finished, this, [this] { m_stat.clear(); core_stat_open(0); refresh(); });
    core_stat_open(1);
    m_stat->move(x() + width() + 12, y());
    m_stat->show();
}

void MainWindow::refreshStat()
{
    if (!m_stat || !core_stat_is_open()) return;
    const int n = calc_stat_count();
    m_statCount->setText(QStringLiteral("n=%1").arg(n));
    if (m_statList->count() == n) return;
    m_statList->clear();
    for (int i = 0; i < n; i++) {
        char buf[300];
        core_stat_text(i, buf, sizeof(buf));
        m_statList->addItem(QString::fromUtf8(buf));
    }
}

void MainWindow::statCommand(int idc)
{
    const int row = m_statList->currentRow();
    switch (idc) {
    case IDC_BUTTON_RET:  activateWindow(); setFocus(); break;
    case IDC_BUTTON_LOAD: core_stat_load(row < 0 ? calc_stat_count() : row); break;
    case IDC_BUTTON_CD:   if (row >= 0) core_stat_delete(row); break;
    case IDC_BUTTON_CAD:  core_stat_clear(); break;
    }
    refresh();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    QSettings s;
    s.setValue(QStringLiteral("layout"), core_layout());
    s.setValue(QStringLiteral("UseSep"), bool(core_grouping()));
    s.setValue(QStringLiteral("pos"), pos());
    QMainWindow::closeEvent(e);
}
