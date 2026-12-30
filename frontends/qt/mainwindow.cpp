#include "mainwindow.h"
#include "history.h"
#include "stacklines.h"
#include "theme.h"
#include "calc_core.h"
#include <QtWidgets>

using calc32::Form;
using calc32::Kind;

static const int DISPLAY_FONT = 19, DISPLAY_FONT_MIN = 6;       // pixels

static QString fromUtf8(const std::string &s) { return QString::fromStdString(s); }
static QString withoutAccessKeys(QString s) { return s.replace(QLatin1Char('&'), QLatin1String("&&")); }

MainWindow::MainWindow(int percent) : m_percent(percent)
{
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    setFocusPolicy(Qt::StrongFocus);
}

MainWindow::~MainWindow()
{
    closeStatistics();
}

QDialog *MainWindow::statDialog() const { return m_stat; }

std::vector<calc32::Theme> MainWindow::themes() const
{
    std::vector<calc32::Theme> list;
    for (const Theme &t : ::themes()) list.push_back({ t.key.toStdString(), t.name.toStdString() });
    return list;
}

void MainWindow::setTheme(const std::string &key)
{
    if (QWidget *lcd = control(IDC_TEXT_OUTPUT)) lcd->setFont(QFont());     // or a bold one would stay
    applyTheme(fromUtf8(key));
    if (control(IDC_TEXT_OUTPUT)) fitDisplayFont();             // a new style sheet resets the fonts of the controls
}

// ---------- controls ----------

QLabel *MainWindow::createDisplay(const calc32::Control &c, QWidget *parent)
{
    auto *l = new QLabel(parent);
    l->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    l->setProperty("role", QStringLiteral("field"));
    l->setProperty("number", true);                             // for a theme with a bold one
    l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    l->setAutoFillBackground(true);
    l->setBackgroundRole(QPalette::Base);
    l->setMargin(4);
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->setCursor(Qt::IBeamCursor);
    l->setContextMenuPolicy(Qt::CustomContextMenu);
    const std::vector<calc32::Menu> menu = c.menu;
    connect(l, &QWidget::customContextMenuRequested, this, [this, l, menu](const QPoint &pos) { displayMenu(menu, l->mapToGlobal(pos)); });
    l->installEventFilter(this);
    return l;
}

// One field around the number and what is above it
QFrame *MainWindow::frameAround(QLabel *number, int above)
{
    const QRect field = number->geometry();
    auto *frame = new QFrame(number->parentWidget());
    frame->setFrameStyle(number->frameStyle());
    frame->setProperty("role", number->property("role"));
    number->setProperty("role", QVariant());
    frame->setBackgroundRole(QPalette::Base);
    frame->setAutoFillBackground(true);
    frame->setGeometry(field);
    number->setParent(frame);
    number->setFrameStyle(QFrame::NoFrame);
    number->setAutoFillBackground(false);                       // the frame does it; at 110% this one would cover the lower edge
    number->setGeometry(1, above + 1, field.width() - 2, field.height() - above - 2);
    return frame;
}

void MainWindow::addStack(QLabel *number)
{
    const int height = CORE_STACK * StackLines::LINE;
    m_stack = new StackLines(frameAround(number, height + 2));
    m_stack->setGeometry(number->margin() + 1, 3, number->width() - 2 * number->margin(), height);
}

// The small line above the number: another label. Its font is in theme.cpp, its colours in the themes
void MainWindow::addExpression(QLabel *number, const std::vector<calc32::Menu> &menu)
{
    const int height = 18;                                      // with the thin line below it
    m_expression = new QLabel(frameAround(number, height));
    m_expression->setObjectName(QStringLiteral("expression"));
    m_expression->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_expression->setIndent(0);                                 // otherwise Qt adds one, because the thin line is a border
    m_expression->setGeometry(number->margin() + 1, 1, number->width() - 2 * number->margin(), height);
    m_expression->setContextMenuPolicy(Qt::CustomContextMenu);
    m_expression->installEventFilter(this);
    connect(m_expression, &QWidget::customContextMenuRequested, this,
            [this, menu](const QPoint &pos) { displayMenu(menu, m_expression->mapToGlobal(pos)); });
}

// The list draws the background, not its viewport: at 110% that one gets a pixel larger and would cover the frame
static void drawBackground(QListWidget *list)
{
    list->setProperty("role", QStringLiteral("field"));
    list->viewport()->setAutoFillBackground(false);
    list->setAutoFillBackground(true);
    list->setBackgroundRole(QPalette::Base);
}

QWidget *MainWindow::createControl(const calc32::Control &c, QWidget *parent)
{
    const QString text = withoutAccessKeys(fromUtf8(c.text));
    const int id = c.id;
    QWidget *w = nullptr;

    switch (c.kind) {
    case Kind::Button: {
        auto *b = new QPushButton(text, parent);
        b->setAutoDefault(false);
        b->setProperty("role", QString::fromLatin1(roleName(c.role)));
        w = b;
        break;
    }
    case Kind::Radio: { auto *r = new QRadioButton(text, parent); r->setAutoExclusive(false); w = r; break; }
    case Kind::Check: w = new QCheckBox(text, parent); break;
    case Kind::Combo: {
        auto *box = new QComboBox(parent);
        box->setMaxVisibleItems(16);
        connect(box, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, id](int index) { if (m_events) m_events->choose(id, index); });
        box->installEventFilter(this);
        w = box;
        break;
    }
    case Kind::List: {
        auto *list = new QListWidget(parent);
        drawBackground(list);
        connect(list, &QListWidget::itemDoubleClicked, this, [this] { command(IDC_BUTTON_LOAD); });
        w = list;
        break;
    }
    case Kind::History: {
        auto *list = new HistoryList(parent);
        drawBackground(list);
        connect(list, &QListWidget::itemDoubleClicked, this,
                [this, id, list](QListWidgetItem *item) { if (m_events) m_events->choose(id, list->row(item)); });
        // only one of them is highlighted, for the display see eventFilter
        connect(list, &QListWidget::itemPressed, this, [this] { qobject_cast<QLabel *>(control(IDC_TEXT_OUTPUT))->setSelection(0, 0); });
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        const std::vector<calc32::Menu> menu = c.menu;
        connect(list, &QWidget::customContextMenuRequested, this, [this, list, menu](const QPoint &pos) {
            if (list->itemAt(pos)) displayMenu(menu, list->viewport()->mapToGlobal(pos));
        });
        w = list;
        break;
    }
    case Kind::Frame: {
        auto *f = new QFrame(parent);
        f->setFrameStyle(QFrame::Box | QFrame::Sunken);
        f->setProperty("role", QStringLiteral("group"));
        f->lower();
        w = f;
        break;
    }
    case Kind::Bit: {
        auto *b = new QPushButton(parent);
        b->setCheckable(true);
        b->setProperty("role", QStringLiteral("bit"));
        b->setToolTip(text);
        b->setAccessibleName(text);
        w = b;
        break;
    }
    case Kind::Broom:
        w = new BroomButton(parent);
        w->setToolTip(fromUtf8(c.text));
        w->setAccessibleName(fromUtf8(c.text));
        break;
    case Kind::Display: w = createDisplay(c, parent); break;
    case Kind::Label:
    case Kind::Indicator: {
        auto *l = new QLabel(text, parent);
        if (c.kind == Kind::Indicator) l->setFrameStyle(QFrame::Panel | QFrame::Sunken);
        l->setAlignment((c.kind == Kind::Indicator ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter);
        l->setProperty("role", c.kind == Kind::Indicator ? QStringLiteral("indicator") : QString::fromLatin1(roleName(c.role)));
        w = l;
        break;
    }
    }
    w->setGeometry(c.rect.x, c.rect.y, c.rect.w, c.rect.h);
    if (c.expression) addExpression(qobject_cast<QLabel *>(w), c.menu);
    if (c.stack)      addStack(qobject_cast<QLabel *>(w));
    if (c.kind != Kind::Combo && c.kind != Kind::List) w->setFocusPolicy(Qt::NoFocus);
    if (c.kind != Kind::Frame) w->setObjectName(QStringLiteral("id%1").arg(id));
    if (auto *b = qobject_cast<QAbstractButton *>(w))
        connect(b, &QAbstractButton::clicked, this, [this, id] { command(id); });
    return w;
}

void MainWindow::buildForm(Form form, const calc32::Page &page)
{
    if (form == Form::Statistics) { openStatistics(page); return; }

    m_controls.clear();
    m_stack = nullptr;
    delete m_broom;
    auto *contents = new QWidget;
    int right = 0;                                              // of the controls: the broom ends there too
    for (const calc32::Control &c : page.controls) right = qMax(right, c.rect.x + c.rect.w);
    for (const calc32::Control &c : page.controls) {
        QWidget *w = createControl(c, contents);
        if (c.id != IDC_STATIC) m_controls.insert(c.id, w);
        if (c.kind != Kind::Broom || menuBar()->isNativeMenuBar()) continue;
        const int height = QFontMetrics(menuBar()->font()).height();
        w->setParent(menuBar());
        w->setFixedSize(height + 4, height);
        w->show();
        m_broom = w;
        m_broomMargin = page.width - right;
        menuBar()->installEventFilter(this);                    // placeBroom
    }
    contents->setFixedSize(page.width, page.height);
    setCentralWidget(contents);                                 // deletes the old one
    contents->show();                                           // now, or the window has no size for a moment, disappears and comes back at another place
    setWindowTitle(fromUtf8(page.title));
    layout()->setSizeConstraint(QLayout::SetFixedSize);
    placeBroom();
    setFocus();
}

// To the right end of the menu bar, close to the history
void MainWindow::placeBroom()
{
    if (m_broom) m_broom->move(menuBar()->width() - m_broomMargin - m_broom->width(), menuBar()->height() - m_broom->height());
}

void MainWindow::openStatistics(const calc32::Page &page)
{
    m_stat = new QDialog(this, Qt::Tool);
    m_stat->setAttribute(Qt::WA_DeleteOnClose);
    m_stat->setWindowTitle(fromUtf8(page.title));
    m_stat->setFixedSize(page.width, page.height);
    m_statControls.clear();
    for (const calc32::Control &c : page.controls) m_statControls.insert(c.id, createControl(c, m_stat));
    connect(m_stat, &QDialog::finished, this, [this] {
        m_stat.clear();
        m_statControls.clear();
        if (m_events) m_events->closed(Form::Statistics);
    });
    // to the right of the main window, but not outside the screen
    const int gap = 12;
    m_stat->move(qMin(x() + width() + gap, screen()->availableGeometry().right() - page.width - gap), y());
    m_stat->show();
}

void MainWindow::closeStatistics()
{
    if (m_stat) m_stat->disconnect(this);                       // this was not the user
    delete m_stat;
    m_statControls.clear();
}

void MainWindow::activateForm(Form form)
{
    if (form == Form::Main) activateWindow();
    else if (m_stat)        m_stat->raise();
}

// ---------- menus ----------

void MainWindow::buildMenu(const std::vector<calc32::Menu> &menu)
{
    for (const QAction *old : menuBar()->actions()) old->menu()->deleteLater();         // clear() leaves them in the memory
    menuBar()->clear();
    m_actions.clear();
    for (const calc32::Menu &m : menu) {
        QMenu *popup = menuBar()->addMenu(fromUtf8(m.text));
        connect(popup, &QMenu::aboutToShow, this, [this] { if (m_events) m_events->menuOpening(); });
        fillMenu(popup, m.items, m.exclusive);
    }
}

void MainWindow::fillMenu(QMenu *menu, const std::vector<calc32::Menu> &items, bool exclusive)
{
    QActionGroup *group = exclusive ? new QActionGroup(menu) : nullptr;
    for (const calc32::Menu &m : items) {
        if (!m.items.empty()) { fillMenu(menu->addMenu(fromUtf8(m.text)), m.items, m.exclusive); continue; }
        if (!m.id)            { menu->addSeparator(); continue; }
        // The text after \t is shown on the right; the keys themselves are handled by keyPressEvent
        QAction *a = menu->addAction(fromUtf8(m.text));
        a->setCheckable(m.checkable);
        if (group) group->addAction(a);
        // Queued call: the command may rebuild the menu it came from
        const int id = m.id;
        connect(a, &QAction::triggered, this, [this, id] { command(id); }, Qt::QueuedConnection);
        m_actions.insert(id, a);
    }
}

void MainWindow::displayMenu(const std::vector<calc32::Menu> &items, const QPoint &globalPos)
{
    if (m_events) m_events->menuOpening();                      // updates the actions of the menu bar
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (const calc32::Menu &m : items) {
        QAction *a = menu->addAction(fromUtf8(m.text));
        if (const QAction *same = m_actions.value(m.id)) a->setEnabled(same->isEnabled());
        const int id = m.id;
        connect(a, &QAction::triggered, this, [this, id] { command(id); });
    }
    menu->popup(globalPos);
}

// ---------- state ----------

void MainWindow::showState(const calc32::State &state)
{
    for (const auto &s : state) {
        if (QWidget *w = m_controls.value(s.first))           showControl(w, s.second);
        else if (QWidget *stat = m_statControls.value(s.first)) showControl(stat, s.second);
        else if (QAction *a = m_actions.value(s.first)) {
            a->setEnabled(s.second.enabled);
            if (a->isCheckable()) a->setChecked(s.second.checked);
        }
    }
}

void MainWindow::showControl(QWidget *w, const calc32::ItemState &state)
{
    w->setEnabled(state.enabled);
    w->setVisible(state.visible);

    if (w == control(IDC_TEXT_OUTPUT)) {
        setDisplay(fromUtf8(state.text));
        setExpression(fromUtf8(state.expression));
        QStringList stack;
        for (const std::string &line : state.list) stack << fromUtf8(line);
        if (m_stack) m_stack->setLines(stack);
    } else if (auto *b = qobject_cast<QAbstractButton *>(w)) {
        b->setChecked(state.checked);
        b->setText(withoutAccessKeys(fromUtf8(state.text)));
    } else if (auto *l = qobject_cast<QLabel *>(w)) {
        l->setText(fromUtf8(state.text));
    } else {
        QStringList lines;
        for (const std::string &line : state.list) lines << fromUtf8(line);
        if (auto *history = qobject_cast<HistoryList *>(w)) {
            history->setLines(lines);
        } else if (auto *box = qobject_cast<QComboBox *>(w)) {
            const QSignalBlocker quiet(box);                    // only the user's choice is an event
            QStringList shown;
            for (int i = 0; i < box->count(); i++) shown << box->itemText(i);
            if (shown != lines) { box->clear(); box->addItems(lines); }
            box->setCurrentIndex(state.current);
        } else if (auto *list = qobject_cast<QListWidget *>(w)) {
            if (list->count() != lines.size()) { list->clear(); list->addItems(lines); }
            for (int i = 0; i < list->count(); i++) list->item(i)->setText(lines[i]);       // F-E; the selection stays
        }
    }
}

void MainWindow::setDisplay(const QString &text)
{
    auto *lcd = qobject_cast<QLabel *>(control(IDC_TEXT_OUTPUT));
    if (lcd->text() == text) return;                            // do not lose the selection
    lcd->setText(text);
    lcd->setSelection(0, 0);                                    // the old selection does not apply to the new number
    if (auto *history = centralWidget()->findChild<HistoryList *>()) history->clearSelection();
    fitDisplayFont();
}

// A long one loses its beginning, so that what is being typed stays in sight; the tool tip has all of it
void MainWindow::setExpression(const QString &text)
{
    if (!m_expression) return;
    m_expression->ensurePolished();                             // the font comes from the style sheet
    const int width = m_expression->contentsRect().width() - 2;         // the widths of the letters are rounded
    const QString line = m_expression->fontMetrics().elidedText(text, Qt::ElideLeft, width);
    m_expression->setText(line);
    m_expression->setToolTip(line == text ? QString() : QStringLiteral("<qt>%1</qt>").arg(text));       // <qt>: it is wrapped
}

// Long numbers do not fit: shrink the font
void MainWindow::fitDisplayFont()
{
    auto *lcd = qobject_cast<QLabel *>(control(IDC_TEXT_OUTPUT));
    QFont f = font();
    lcd->ensurePolished();
    f.setWeight(lcd->font().weight());                              // a theme can make it bold
    for (int px = DISPLAY_FONT; px >= DISPLAY_FONT_MIN; px--) {
        f.setPixelSize(px);
        if (QFontMetrics(f).horizontalAdvance(lcd->text()) <= lcd->contentsRect().width() - 2 * lcd->margin() - 2) break;
    }
    lcd->setFont(f);
}

void MainWindow::flashButton(int id)
{
    if (auto *b = qobject_cast<QPushButton *>(control(id))) {
        b->setDown(true);
        QTimer::singleShot(100, b, [b] { b->setDown(false); });
    }
}

void MainWindow::showAbout(const std::string &name, const std::string &version, const std::string &text)
{
    QMessageBox::about(this, fromUtf8(name), QStringLiteral("<b>%1</b> %2<br>%3")
        .arg(fromUtf8(name), fromUtf8(version), fromUtf8(text).replace(QLatin1Char('\n'), QLatin1String("<br>"))));
}

bool MainWindow::ask(const std::string &title, const std::string &text, const std::string &yes, const std::string &no)
{
    QMessageBox box(QMessageBox::Question, fromUtf8(title), fromUtf8(text), QMessageBox::NoButton, this);
    const QAbstractButton *accept = box.addButton(fromUtf8(yes), QMessageBox::AcceptRole);
    box.addButton(fromUtf8(no), QMessageBox::RejectRole);
    box.exec();
    return box.clickedButton() == accept;
}

void MainWindow::restart()
{
    m_restart = true;
    close();                                                    // saves the settings
    QCoreApplication::quit();
}

std::string MainWindow::selectedText() const
{
    const QString part = qobject_cast<QLabel *>(control(IDC_TEXT_OUTPUT))->selectedText();
    auto *history = centralWidget()->findChild<HistoryList *>();
    return (part.isEmpty() && history ? history->selectedResult() : part).toStdString();
}

int MainWindow::selectedRow() const
{
    auto *list = qobject_cast<QListWidget *>(m_statControls.value(IDC_LIST_STAT));
    return list ? list->currentRow() : -1;
}

// ---------- the user ----------

bool MainWindow::event(QEvent *e)
{
    const QEvent::Type t = e->type();
    if (t == QEvent::ThemeChange || t == QEvent::StyleChange || t == QEvent::ApplicationPaletteChange || t == QEvent::ApplicationFontChange)
        QTimer::singleShot(0, this, [this] { const QString theme = lostTheme(); if (!theme.isEmpty()) setTheme(theme.toStdString()); });       // now Qt is still busy with the change
    return QMainWindow::event(e);
}

bool MainWindow::eventFilter(QObject *o, QEvent *e)
{
    if (o == menuBar()) {
        if (e->type() == QEvent::Resize) placeBroom();
        return false;
    }
    // after a unit was chosen its list has the focus and takes letters, arrows and Space; the number is for the calculator
    if (qobject_cast<QComboBox *>(o)) {
        auto *key = e->type() == QEvent::KeyPress ? static_cast<QKeyEvent *>(e) : nullptr;
        const QChar c = key && !key->text().isEmpty() ? key->text().at(0) : QChar();
        if (!c.isPrint() || c.isLetter() || c.isSpace()) return false;
        setFocus();
        keyPressEvent(key);
        return true;
    }
    if (e->type() == QEvent::MouseButtonPress)                  // the display is chosen now
        if (auto *history = centralWidget()->findChild<HistoryList *>()) history->clearSelection();
    // a double click selects the whole number, not just the part before the separator
    if (e->type() == QEvent::MouseButtonDblClick && o == control(IDC_TEXT_OUTPUT)) {
        auto *lcd = static_cast<QLabel *>(o);
        lcd->setSelection(0, int(lcd->text().size()));
        return true;
    }
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::keyPressEvent(QKeyEvent *e)
{
    const int k = e->key();
    const bool other = e->modifiers() & (Qt::AltModifier | Qt::MetaModifier);
    if (other || !m_events) { QMainWindow::keyPressEvent(e); return; }

    if (e->matches(QKeySequence::Copy))  { command(IDM_EDIT_COPY);  return; }
    if (e->matches(QKeySequence::Paste)) { command(IDM_EDIT_PASTE); return; }

    calc32::KeyPress press;
    press.repeat = e->isAutoRepeat();
    switch (k) {
    case Qt::Key_Return: case Qt::Key_Enter: press.key = CORE_KEY_RETURN; break;
    case Qt::Key_Escape:    press.key = CORE_KEY_ESCAPE; break;
    case Qt::Key_Backspace: press.key = CORE_KEY_BACK; break;
    case Qt::Key_Delete:    press.key = CORE_KEY_DELETE; break;
    case Qt::Key_Insert:    press.key = CORE_KEY_INSERT; break;
    default:
        press.ctrl = e->modifiers() & Qt::ControlModifier;
        if (k >= Qt::Key_F2 && k <= Qt::Key_F12) press.key = CORE_KEY_F2 + (k - Qt::Key_F2);
        else if (press.ctrl && k >= Qt::Key_A && k <= Qt::Key_Z) press.ch = char('A' + (k - Qt::Key_A));
        else if (!press.ctrl && e->text().size() == 1) {
            if (e->text().at(0).unicode() < 128) press.ch = e->text().at(0).toLatin1();
            else                                 press.letter = e->text().toUpper().toStdString();
        }
    }
    if (!m_events->key(press)) QMainWindow::keyPressEvent(e);
}

// Where the window was closed, if there still is a screen. It is the place of the contents: under X11 the frame comes later,
// and with the place of the frame the window would be a title bar higher at every start
void MainWindow::restorePlace()
{
    const QVariant pos = QSettings().value(QStringLiteral("pos"));
    const QRect place(pos.toPoint() / (m_percent / 100.0), sizeHint());
    if (pos.isValid() && QGuiApplication::screenAt(QPoint(place.center().x(), place.top()))) setGeometry(place);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    QSettings().setValue(QStringLiteral("pos"), geometry().topLeft() * (m_percent / 100.0));
    if (m_events) m_events->closed(Form::Main);
    QMainWindow::closeEvent(e);
}
