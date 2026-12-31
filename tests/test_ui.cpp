// Window tests: mouse, keyboard, menus, clipboard, layout.
#include "keys.h"
#include "app.h"
#include "layout.h"
#include "mainwindow.h"
#include "stacklines.h"
#include "system.h"
#include "theme.h"
#include <QtTest>
#include <QtWidgets>
#include <random>

// Passes everything on to the window and remembers what it must show. Without the modal boxes: they have their own tests
struct Recorder : calc32::Window {
    MainWindow &w;
    calc32::State state;
    explicit Recorder(MainWindow &window) : w(window) {}
    void setEvents(calc32::Events *events) override { w.setEvents(events); }
    std::vector<calc32::Theme> themes() const override { return w.themes(); }
    void setTheme(const std::string &key) override { w.setTheme(key); }
    void buildForm(calc32::Form form, const calc32::Page &page) override { w.buildForm(form, page); }
    void closeStatistics() override { w.closeStatistics(); }
    void activateForm(calc32::Form form) override { w.activateForm(form); }
    void focusKeys() override { w.focusKeys(); }
    void buildMenu(const std::vector<calc32::Menu> &menu) override { w.buildMenu(menu); }
    void showState(const calc32::State &s) override { state = s; w.showState(s); }
    void flashButton(int id) override { w.flashButton(id); }
    void showAbout(const std::string &, const std::string &, const std::string &) override {}
    bool ask(const std::string &, const std::string &, const std::string &, const std::string &) override { return false; }
    void restart() override {}
    std::string selectedText() const override { return w.selectedText(); }
    int selectedRow() const override { return w.selectedRow(); }
};

// What the user knows: the themes must not change by accident. In the order of the menu
struct Colours { const char *key; unsigned window, base, text, disabled, highlight, highlightText, red, blue, purple; };
static const Colours colours[] = {
    { "light",   0xECE9D8, 0xFFFFFF, 0x000000, 0xA5A294, 0x2F65C0, 0xFFFFFF, 0xE00000, 0x0000E0, 0xC000C0 },
    { "classic", 0xD4D0C8, 0xFFFFFF, 0x000000, 0x808080, 0x0A246A, 0xFFFFFF, 0xFF0000, 0x0000FF, 0xFF00FF },
    { "dark",    0x24262B, 0x17181B, 0xE8E8E8, 0x6C7078, 0x3D7BD9, 0xFFFFFF, 0xFF8A80, 0x8AB8FF, 0xE3A1F5 },
};

class TestUi : public QObject
{
    Q_OBJECT
    MainWindow *w = nullptr;
    calc32::App *app = nullptr;
    QtClipboard clipboardQt;
    QtSettings settings;
    enum { Light, Classic, Dark };                              // as in the menu
    QString lcd() const { return qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT))->text(); }
    void click(const QString &keys)
    {
        for (const std::string &k : splitKeys(keys.toStdString())) {
            QWidget *b = w->control(keyId(k));
            QVERIFY2(b, k.c_str());
            QTest::mouseClick(b, Qt::LeftButton);
        }
    }
    void close() { delete app; app = nullptr; delete w; w = nullptr; }
    void open(int layout, const std::string &language = "ru", int theme = Light)
    {
        close();
        settings.setValue("layout", std::to_string(layout));
        settings.setValue("language", language);
        settings.setValue("theme", themes()[theme].key.toStdString());
        settings.setValue("UseSep", "false");
        settings.setValue("scale", "100");
        settings.setValue("history", "false");
        settings.setValue("expression", "false");
        settings.setValue("bits", "false");
        w = new MainWindow;
        app = new calc32::App(*w, clipboardQt, settings, qtSystem());
        app->start();
        w->show();
    }
    QTemporaryDir home;                                         // for the settings

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("calc32-test"));
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, home.path());         // the same test can run several times at once
        QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    }
    void cleanupTestCase() { close(); }

    void mouse()
    {
        open(LAYOUT_STANDARD);
        click(QStringLiteral("12.5 * 8 ="));  QCOMPARE(lcd(), QStringLiteral("100,"));
        click(QStringLiteral("c 7 / 2 ="));   QCOMPARE(lcd(), QStringLiteral("3,5"));
        click(QStringLiteral("5 ms"));        QCOMPARE(qobject_cast<QLabel *>(w->control(IDC_TEXT_MEMORY))->text(), QStringLiteral("M"));
        click(QStringLiteral("c 1 / 0 ="));   QCOMPARE(lcd(), QString::fromUtf8("Ошибка"));
    }

    void keyboard()
    {
        open(LAYOUT_STANDARD);
        QTest::keyClicks(w, QStringLiteral("12,5*8"));
        QTest::keyClick(w, Qt::Key_Return);    QCOMPARE(lcd(), QStringLiteral("100,"));
        QTest::keyClick(w, Qt::Key_Escape);    QCOMPARE(lcd(), QStringLiteral("0,"));
        QTest::keyClicks(w, QStringLiteral("99"));
        QTest::keyClick(w, Qt::Key_Backspace); QCOMPARE(lcd(), QStringLiteral("9,"));
        QTest::keyClicks(w, QStringLiteral("@")); QCOMPARE(lcd(), QStringLiteral("3,"));
        auto *sign = qobject_cast<QPushButton *>(w->control(IDC_BUTTON_SIGN));
        QTest::keyClick(w, Qt::Key_F9);        QCOMPARE(lcd(), QStringLiteral("-3,"));
        QVERIFY(sign->isDown());                                // looks pressed for a moment
        QTRY_VERIFY(!sign->isDown());
        QTest::keyClick(w, Qt::Key_Enter, Qt::KeypadModifier);
    }

    // what the calculator gets from Qt for every key; what it does then is in test_app
    void everyKey()
    {
        struct Spy : calc32::Events {
            std::vector<calc32::KeyPress> keys;
            std::vector<int> commands;
            void command(int id) override { commands.push_back(id); }
            bool key(const calc32::KeyPress &press) override { keys.push_back(press); return true; }
            void choose(int, int) override {}
            void menuOpening() override {}
            void closed(calc32::Form) override {}
        } spy;
        open(LAYOUT_SCIENTIFIC);
        w->setEvents(&spy);
        const auto end = qScopeGuard([this] { w->setEvents(app); });
        auto one = [&](int key, char ch, bool ctrl) {
            if (spy.keys.size() == 2 && !spy.keys[0].key && !spy.keys[0].ch) spy.keys.erase(spy.keys.begin());      // Ctrl itself
            const bool same = spy.keys.size() == 1 && spy.commands.empty() && spy.keys[0].key == key && spy.keys[0].ch == ch
                && spy.keys[0].ctrl == ctrl && !spy.keys[0].repeat;
            spy.keys.clear();
            return same;
        };
        const QList<QPair<int, int>> special = {
            { Qt::Key_Return, CORE_KEY_RETURN }, { Qt::Key_Enter, CORE_KEY_RETURN },    { Qt::Key_Escape, CORE_KEY_ESCAPE },
            { Qt::Key_Backspace, CORE_KEY_BACK }, { Qt::Key_Delete, CORE_KEY_DELETE },  { Qt::Key_Insert, CORE_KEY_INSERT },
            { Qt::Key_F2, CORE_KEY_F2 },    { Qt::Key_F3, CORE_KEY_F3 },    { Qt::Key_F4, CORE_KEY_F4 },    { Qt::Key_F5, CORE_KEY_F5 },
            { Qt::Key_F6, CORE_KEY_F6 },    { Qt::Key_F7, CORE_KEY_F7 },    { Qt::Key_F8, CORE_KEY_F8 },    { Qt::Key_F9, CORE_KEY_F9 },
            { Qt::Key_F10, CORE_KEY_F10 },  { Qt::Key_F11, CORE_KEY_F11 },  { Qt::Key_F12, CORE_KEY_F12 } };
        for (const auto &k : special) { QTest::keyClick(w, Qt::Key(k.first)); QVERIFY2(one(k.second, 0, false), qPrintable(QString::number(k.first))); }
        for (char ch = 33; ch < 127; ch++) { QTest::keyClicks(w, QString(QLatin1Char(ch))); QVERIFY2(one(0, ch, false), &ch); }
        QTest::keyClick(w, Qt::Key_5, Qt::KeypadModifier);                      QVERIFY(one(0, '5', false));
        for (int k = Qt::Key_A; k <= Qt::Key_Z; k++) {
            const QKeySequence ctrl(Qt::CTRL | Qt::Key(k));                     // Ctrl+C, Ctrl+V; a desktop may have others, too
            if (QKeySequence::keyBindings(QKeySequence::Copy).contains(ctrl) || QKeySequence::keyBindings(QKeySequence::Paste).contains(ctrl)) continue;
            QTest::keyClick(w, Qt::Key(k), Qt::ControlModifier);
            QVERIFY2(one(0, char('A' + k - Qt::Key_A), true), qPrintable(ctrl.toString()));
        }
        for (Qt::KeyboardModifier other : { Qt::AltModifier, Qt::MetaModifier }) QTest::keyClick(w, Qt::Key_5, other);
        QVERIFY(spy.keys.empty());                                              // for the menu and the desktop
        QKeyEvent russian(QEvent::KeyPress, 0x424, Qt::NoModifier, QString(QChar(0x444)));      // F in another layout
        QCoreApplication::sendEvent(w, &russian);
        QVERIFY(!spy.keys.empty() && spy.keys[0].letter == "Ф");                QVERIFY(one(0, 0, false));
        QKeyEvent held(QEvent::KeyPress, Qt::Key_5, Qt::NoModifier, QStringLiteral("5"), true);
        QCoreApplication::sendEvent(w, &held);
        QVERIFY(spy.keys.size() == 1 && spy.keys[0].repeat);

        spy.keys.clear();
        QTest::keyClick(w, Qt::Key_C, Qt::ControlModifier);
        QTest::keyClick(w, Qt::Key_V, Qt::ControlModifier);
        QVERIFY(spy.commands == std::vector<int>({ IDM_EDIT_COPY, IDM_EDIT_PASTE }));
    }

    // a click in the middle of every button of every mode is the command of this button
    void everyButton()
    {
        struct Spy : calc32::Events {
            std::vector<int> commands;
            void command(int id) override { commands.push_back(id); }
            bool key(const calc32::KeyPress &) override { return false; }
            void choose(int, int) override {}
            void menuOpening() override {}
            void closed(calc32::Form) override {}
        } spy;
        for (int l = 0; l <= LAYOUT_RPN; l++) for (bool hex : { false, true }) {
            if (hex && l != LAYOUT_SCIENTIFIC && l != LAYOUT_RPN) continue;
            open(l);
            for (int part : { int(calc32::IDM_HISTORY), int(calc32::IDM_EXPRESSION), int(calc32::IDM_BITS) }) app->command(part);
            if (hex) app->command(IDC_RADIO_HEX);
            app->command(IDC_BUTTON_1);
            app->command(IDC_BUTTON_EQU);
            QCoreApplication::processEvents();
            w->setEvents(&spy);
            const auto end = qScopeGuard([this] { w->setEvents(app); });
            int buttons = 0;
            for (auto *b : w->findChildren<QAbstractButton *>()) {
                if (!b->isVisible() || !b->isEnabled() || !b->objectName().startsWith(QLatin1String("id"))) continue;
                const QPoint place = b->mapTo(w, b->rect().center());
                QCOMPARE(w->childAt(place), static_cast<QWidget *>(b));
                QTest::mouseClick(b, Qt::LeftButton);
                QVERIFY2(spy.commands.size() == 1 && spy.commands[0] == b->objectName().mid(2).toInt(), qPrintable(b->objectName()));
                spy.commands.clear();
                buttons++;
            }
            QVERIFY(buttons > 20 + 64);
        }
    }

    void aboutBox()
    {
        open(LAYOUT_STANDARD);
        QString title, text;
        QSize button;
        QTimer waiting;                                         // the box appears when the menu command is executed
        connect(&waiting, &QTimer::timeout, this, [&] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (box) { title = box->windowTitle(); text = box->text(); button = box->buttons().first()->size(); box->accept(); }
        });
        waiting.start(10);
        for (int theme : { Light, Dark, Classic }) {
            app->command(calc32::IDM_THEME_FIRST + theme);
            title.clear();
            triggerMenu(QStringLiteral("О программе"));
            QTRY_COMPARE(title, QStringLiteral("Calc32"));
            QVERIFY(text.startsWith(QStringLiteral("<b>Calc32</b> " CALC_VERSION "<br>")));
            QVERIFY(text.contains(QStringLiteral("Ratpack")) && text.contains(QStringLiteral("Qt ") + QLatin1String(qVersion())) && !text.contains(QLatin1Char('\n')));
            QVERIFY2(button.width() >= 70 && button.height() >= 20, qPrintable(QStringLiteral("%1x%2").arg(button.width()).arg(button.height())));      // OK
        }
    }

    // Options -> Scale is multiplied by the factor of the user
    void scaleOfTheProgram()
    {
        QCOMPARE(scaleFactor("", 150), QByteArray("1.5"));
        QCOMPARE(scaleFactor("1.5", 200), QByteArray("3"));
        QCOMPARE(scaleFactor("2", 125), QByteArray("2.5"));
        for (const char *wrong : { "0", "-1", "large" }) QCOMPARE(scaleFactor(wrong, 125), QByteArray("1.25"));
        // the place of the window is saved in pixels of 100 %
        open(LAYOUT_STANDARD);
        close();
        MainWindow large(200);
        calc32::App calculator(large, clipboardQt, settings, qtSystem());
        calculator.start();
        large.move(100, 60);
        large.close();
        QCOMPARE(QSettings().value(QStringLiteral("pos")).toPoint(), QPoint(200, 120));
        large.move(0, 0);
        large.restorePlace();
        QCOMPARE(large.pos(), QPoint(100, 60));
        for (const QPoint &nowhere : { QPoint(90000, 100), QPoint(100, 90000), QPoint(-90000, 100) }) {        // a second screen that is not there any more
            QSettings().setValue(QStringLiteral("pos"), nowhere);
            large.restorePlace();
            QCOMPARE(large.pos(), QPoint(100, 60));
        }
        QSettings().remove(QStringLiteral("pos"));
        large.restorePlace();                                   // the first start
        QCOMPARE(large.pos(), QPoint(100, 60));
    }

    // another mode, panel or language only changes the size of the window. It must not disappear on the way: the window manager
    // would put it somewhere else
    void windowStays()
    {
        struct Watcher : QObject {
            int hidden = 0;
            bool eventFilter(QObject *, QEvent *e) override { hidden += e->type() == QEvent::Hide; return false; }
        } watcher;
        open(LAYOUT_STANDARD);
        w->move(40, 30);
        QCoreApplication::processEvents();
        w->windowHandle()->installEventFilter(&watcher);
        QSize size = w->size();
        for (const char *item : { "Инженерный", "Инженерный RPN", "Перевод", "Обычный", "Журнал", "Строка выражения", "Биты числа", "Инженерный", "Двоичный", "English", "History", "Expression", "Bits",
                                  "Русский", "Обычный" }) {
            triggerMenu(QString::fromUtf8(item));
            for (int i = 0; i < 3; i++) QCoreApplication::processEvents();
            QVERIFY2(!watcher.hidden && w->isVisible(), item);
            QCOMPARE(w->pos(), QPoint(40, 30));
        }
        QCOMPARE(w->size(), size);
    }

    // The left edge of the main window: outside the screen, because that of the tests is narrow
    int roomForStatistics() const { return w->screen()->availableGeometry().right() - 300 - w->width(); }

    // the frame, which comes from the window manager, must not move the window a little further at every start
    void placeOfTheWindow()
    {
        open(LAYOUT_STANDARD);
        close();
        const QPoint place(60, 50);
        QSettings().setValue(QStringLiteral("pos"), place);
        for (int start = 0; start < 4; start++) {
            MainWindow window;
            calc32::App calculator(window, clipboardQt, settings, qtSystem());
            calculator.start();
            window.restorePlace();
            window.show();
            QCoreApplication::processEvents();
            QVERIFY(window.frameGeometry().top() < window.geometry().top());        // there is a frame
            QCOMPARE(window.geometry().topLeft(), place);
            window.close();
            QCOMPARE(QSettings().value(QStringLiteral("pos")).toPoint(), place);
        }
        // the statistics are next to the window, but not outside the screen
        open(LAYOUT_SCIENTIFIC);
        const QRect screen = w->screen()->availableGeometry();
        for (const bool room : { true, false }) {
            w->move(room ? roomForStatistics() : screen.right() - w->width() / 2, 100);
            QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
            QVERIFY(screen.contains(w->statDialog()->geometry()));
            QCOMPARE(w->statDialog()->geometry().left() > w->geometry().right(), room);
            w->statDialog()->close();
            QCoreApplication::processEvents();
        }
    }

    void settingsOfTheOldProgram()
    {
        close();
        const QString name = QCoreApplication::organizationName();
        QCoreApplication::setOrganizationName(QStringLiteral("calc32-test-first"));
        QSettings old(QStringLiteral("reactos-calc-qt"), QStringLiteral("calc"));
        QSettings().clear();
        old.clear();
        takeOldSettings();
        QVERIFY(QSettings().allKeys().isEmpty());
        old.setValue(QStringLiteral("theme"), QStringLiteral("dark"));
        old.setValue(QStringLiteral("layout"), 0);
        old.setValue(QStringLiteral("something"), 1);
        old.sync();
        takeOldSettings();
        QCOMPARE(QSettings().value(QStringLiteral("theme")).toString(), QStringLiteral("dark"));
        QCOMPARE(QSettings().value(QStringLiteral("layout")).toInt(), 0);
        QCOMPARE(QSettings().allKeys().size(), 2);
        QSettings().setValue(QStringLiteral("theme"), QStringLiteral("light"));
        takeOldSettings();                                      // only once
        QCOMPARE(QSettings().value(QStringLiteral("theme")).toString(), QStringLiteral("light"));
        QSettings().clear();
        old.clear();
        QCoreApplication::setOrganizationName(name);
    }

    void scientificKeyboard()
    {
        open(LAYOUT_SCIENTIFIC);
        QTest::keyClicks(w, QStringLiteral("30s"));  QCOMPARE(lcd(), QStringLiteral("0,5"));
        QTest::keyClick(w, Qt::Key_Escape);
        QTest::keyClicks(w, QStringLiteral("255"));
        QTest::keyClick(w, Qt::Key_F5);              QCOMPARE(lcd(), QStringLiteral("FF"));
        QTest::keyClicks(w, QStringLiteral("ab"));   QCOMPARE(lcd(), QStringLiteral("AB"));
        QVERIFY(!w->control(IDC_BUTTON_SIN)->isEnabled());
        QVERIFY(w->control(IDC_RADIO_QWORD)->isVisible());
        QVERIFY(!w->control(IDC_RADIO_DEG)->isVisible());
        QTest::keyClick(w, Qt::Key_F8);              QCOMPARE(lcd(), QStringLiteral("10101011"));
        QVERIFY(!w->control(IDC_BUTTON_2)->isEnabled());
        QTest::keyClicks(w, QStringLiteral("2"));    QCOMPARE(lcd(), QStringLiteral("10101011"));
        QTest::keyClick(w, Qt::Key_F6);
        QVERIFY(w->control(IDC_BUTTON_SIN)->isEnabled());
    }

    void menuSwitchesModes()
    {
        open(LAYOUT_STANDARD);
        auto trigger = [this](const char *name) {
            for (QAction *a : w->menuBar()->findChildren<QAction *>())
                if (a->text().remove(QLatin1Char('&')).startsWith(QString::fromUtf8(name))) { a->trigger(); QCoreApplication::processEvents(); return true; }
            return false;
        };
        QVERIFY(trigger("Инженерный"));  QCOMPARE(core_layout(), int(LAYOUT_SCIENTIFIC)); QVERIFY(w->control(IDC_BUTTON_SIN));
        QVERIFY(trigger("Двоичный"));    QVERIFY(core_checked(IDC_RADIO_BIN));
        QVERIFY(trigger("2 байт"));      QVERIFY(core_checked(IDC_RADIO_WORD));
        QVERIFY(trigger("Перевод"));     QCOMPARE(core_layout(), int(LAYOUT_CONVERSION));
        QVERIFY(trigger("Обычный"));     QCOMPARE(core_layout(), int(LAYOUT_STANDARD));
        QVERIFY(trigger("Группировать")); QVERIFY(core_grouping());
        QVERIFY(trigger("Группировать")); QVERIFY(!core_grouping());
    }

    // all titles of the menu bar are in sight, and a constant goes from the submenu to the display
    void constants()
    {
        for (int l = 0; l <= LAYOUT_RPN; l++) for (bool history : { false, true }) for (const char *language : { "English", "Русский" }) {
            open(l);
            if (history) triggerMenu(QStringLiteral("Журнал"));
            triggerMenu(QString::fromUtf8(language));
            for (const QAction *a : w->menuBar()->actions()) {
                const QRect place = w->menuBar()->actionGeometry(const_cast<QAction *>(a));
                QVERIFY2(!place.isEmpty() && w->menuBar()->rect().contains(place), qPrintable(a->text()));
            }
        }
        open(LAYOUT_SCIENTIFIC);
        QMenu *menu = w->menuBar()->actions().at(2)->menu();
        QCOMPARE(menu->title().remove(QLatin1Char('&')), QStringLiteral("Константы"));
        QCOMPARE(menu->actions().size(), 5);
        triggerMenu(QStringLiteral("Скорость света (c)"));
        QCOMPARE(lcd(), QStringLiteral("299792458,"));
        click(QStringLiteral("hex"));                       // the menu is built again
        menu = w->menuBar()->actions().at(2)->menu();
        QVERIFY(!menu->actions().at(1)->menu()->actions().at(0)->isEnabled());
    }

    void clipboard()
    {
        open(LAYOUT_STANDARD);
        QGuiApplication::clipboard()->setText(QStringLiteral(" 1,5*4= \n"));
        QTest::keyClick(w, Qt::Key_V, Qt::ControlModifier); QCOMPARE(lcd(), QStringLiteral("6,"));
        QTest::keyClick(w, Qt::Key_C, Qt::ControlModifier); QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("6"));
    }

    void selectAndCopy()
    {
        open(LAYOUT_SCIENTIFIC);
        auto *l = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
        QClipboard *cb = QGuiApplication::clipboard();
        click(QStringLiteral("123456"));
        // double click: the whole number, without the trailing separator
        QTest::mouseDClick(l, Qt::LeftButton);
        QCOMPARE(l->selectedText(), QStringLiteral("123456,"));
        QTest::keyClick(w, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(cb->text(), QStringLiteral("123456"));
        QVERIFY(l->hasSelectedText());
        // drag from right to left: a part of the number
        const int y = l->height() / 2, right = l->width() - 6;
        QTest::mouseClick(l, Qt::LeftButton, {}, QPoint(20, y));
        QTest::qWait(QApplication::doubleClickInterval() + 50);
        QTest::mousePress(l, Qt::LeftButton, {}, QPoint(right, y));
        QMouseEvent move(QEvent::MouseMove, QPointF(right - 40, y), l->mapToGlobal(QPoint(right - 40, y)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(l, &move);
        QTest::mouseRelease(l, Qt::LeftButton, {}, QPoint(right - 40, y));
        const QString part = l->selectedText();
        QVERIFY2(!part.isEmpty() && part.size() < 7, qPrintable(part));
        QTest::keyClick(w, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(cb->text(), part);
        // the keyboard still enters digits after selecting
        QVERIFY(QApplication::focusWidget() != l);
        QTest::keyClicks(w, QStringLiteral("7"));
        QCOMPARE(lcd(), QStringLiteral("1234567,"));
        QVERIFY(!l->hasSelectedText());
        // right button
        emit l->customContextMenuRequested(QPoint(5, 5));
        auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        QVERIFY(m && m->actions().size() == 2);
        cb->clear();
        m->actions().at(0)->trigger();
        QCOMPARE(cb->text(), QStringLiteral("1234567"));
        m->close();
    }

    void conversion()
    {
        open(LAYOUT_CONVERSION);
        auto pick = [this](int id, const char *t) {
            auto *c = qobject_cast<QComboBox *>(w->control(id));
            const int i = c->findText(QString::fromUtf8(t));
            if (i < 0) return false;
            c->setCurrentIndex(i);
            return true;
        };
        QVERIFY(pick(IDC_COMBO_CATEGORY, "Длина"));
        QVERIFY(pick(IDC_COMBO_FROM, "миля"));
        QVERIFY(pick(IDC_COMBO_TO, "километр"));
        click(QStringLiteral("2"));
        QTest::mouseClick(w->control(IDC_BUTTON_CONVERT), Qt::LeftButton);
        QCOMPARE(lcd(), QStringLiteral("3,218688"));

        // chosen with the mouse, and then the number is typed: it goes to the calculator, not to the list
        w->activateWindow();
        QTRY_VERIFY(w->isActiveWindow());
        for (int id : { IDC_COMBO_CATEGORY, IDC_COMBO_FROM, IDC_COMBO_TO }) {
            QTest::keyClick(w, Qt::Key_Escape);
            auto *box = qobject_cast<QComboBox *>(w->control(id));
            QTest::mouseClick(box, Qt::LeftButton);
            QTRY_VERIFY(box->view()->isVisible());
            QTest::qWait(QApplication::doubleClickInterval() + 50);         // the same click does not choose
            const QPoint place = box->view()->visualRect(box->model()->index(1, 0)).center();
            QMouseEvent move(QEvent::MouseMove, QPointF(place), box->view()->viewport()->mapToGlobal(place), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(box->view()->viewport(), &move);
            QTest::mouseClick(box->view()->viewport(), Qt::LeftButton, {}, place);
            QTRY_VERIFY(!box->view()->isVisible());
            QCOMPARE(box->currentIndex(), 1);
            QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(box));
            QTest::keyClicks(box, QStringLiteral("1,5"));
            QCOMPARE(lcd(), QStringLiteral("1,5"));
            QTest::keyClicks(w, QStringLiteral("*2="));
            QCOMPARE(lcd(), QStringLiteral("3,"));
            QCOMPARE(box->currentIndex(), 1);
        }
        // and with the keyboard: arrows and letters are for the list
        auto *box = qobject_cast<QComboBox *>(w->control(IDC_COMBO_CATEGORY));
        box->setFocus();
        QTest::keyClick(box, Qt::Key_Home);
        for (int i = 1; i < 4; i++) { QTest::keyClick(box, Qt::Key_Down); QCOMPARE(box->currentIndex(), i); QVERIFY(box->hasFocus()); }
        const QString chosen = box->currentText();
        QKeyEvent letter(QEvent::KeyPress, 0x41C, Qt::NoModifier, QStringLiteral("м"));         // Мощность, Масса
        QCoreApplication::sendEvent(box, &letter);
        QVERIFY(box->currentText().startsWith(QStringLiteral("М")) && box->currentText() != chosen);
        QTest::keyClick(box, Qt::Key_Space);
        QTRY_VERIFY(box->view()->isVisible());
        QTest::keyClick(box->view(), Qt::Key_Escape);
        QTRY_VERIFY(!box->view()->isVisible() && box->hasFocus());
        QCOMPARE(lcd(), QStringLiteral("3,"));
        const int unit = box->currentIndex();
        QTest::keyClicks(box, QStringLiteral("7"));
        QCOMPARE(lcd(), QStringLiteral("7,"));
        QCOMPARE(box->currentIndex(), unit);
        QVERIFY(w->hasFocus());
    }

    // the menus open with the mouse, also with the broom in the menu bar; closing the window saves the settings
    void menusAndClosing()
    {
        open(LAYOUT_SCIENTIFIC);
        w->activateWindow();
        for (const char *item : { "Журнал", "Журнал" }) {
            triggerMenu(QString::fromUtf8(item));
            for (QAction *a : w->menuBar()->actions()) {
                QTest::mouseClick(w->menuBar(), Qt::LeftButton, {}, w->menuBar()->actionGeometry(a).center());
                QCOMPARE(QApplication::activePopupWidget(), static_cast<QWidget *>(a->menu()));
                a->menu()->close();
            }
        }
        triggerMenu(QStringLiteral("Обычный"));
        triggerMenu(QStringLiteral("Группировать"));
        QVERIFY(w->close());
        QCOMPARE(QSettings().value(QStringLiteral("layout")).toInt(), int(LAYOUT_STANDARD));
        QCOMPARE(QSettings().value(QStringLiteral("UseSep")).toString(), QStringLiteral("true"));
        core_set_grouping(0);
    }

    void statistics()
    {
        open(LAYOUT_SCIENTIFIC);
        QVERIFY(!w->control(IDC_BUTTON_AVE)->isEnabled());
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        QVERIFY(w->statDialog());
        click(QStringLiteral("1 dat 2 dat 6 dat ave"));
        QCOMPARE(lcd(), QStringLiteral("3,"));
        auto *list = w->statDialog()->findChild<QListWidget *>();
        QCOMPARE(list->count(), 3);
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);      // the same window
        QCOMPARE(w->statDialog()->findChild<QListWidget *>(), list);
        QWidget *port = list->viewport();
        const QPoint second = list->visualItemRect(list->item(1)).center();
        QTest::mouseClick(port, Qt::LeftButton, {}, second);
        QTest::mouseDClick(port, Qt::LeftButton, {}, second);               // Load
        QCOMPARE(lcd(), QStringLiteral("2,"));
        click(QStringLiteral("fe"));                                        // the numbers in the list follow, the chosen one stays
        QCOMPARE(list->item(1)->text(), QStringLiteral("2.e+0"));
        QCOMPARE(list->currentRow(), 1);
        click(QStringLiteral("fe"));
        QCOMPARE(list->item(1)->text(), QStringLiteral("2"));
        auto button = [this](int id) { return w->statDialog()->findChild<QPushButton *>(QStringLiteral("id%1").arg(id)); };
        QTest::mouseClick(button(IDC_BUTTON_CD), Qt::LeftButton);
        QCOMPARE(list->count(), 2);
        QTest::mouseClick(button(IDC_BUTTON_RET), Qt::LeftButton);
        QTest::keyClicks(w, QStringLiteral("+5="));
        QCOMPARE(lcd(), QStringLiteral("7,"));
        QTest::mouseClick(button(IDC_BUTTON_CAD), Qt::LeftButton);
        QCOMPARE(list->count(), 0);
        w->statDialog()->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!w->statDialog());
        QVERIFY(!w->control(IDC_BUTTON_AVE)->isEnabled());
    }

    // the window of the statistics is beside the main one, there is at most one, and it goes with the mode
    void statisticsWindow()
    {
        open(LAYOUT_SCIENTIFIC);
        w->move(roomForStatistics(), 40);
        auto windows = [this] { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); return w->findChildren<QDialog *>().size(); };
        auto numbers = [this] { return w->statDialog()->findChild<QListWidget *>()->count(); };
        QCOMPARE(windows(), 0);
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        QDialog *box = w->statDialog();
        QVERIFY(box && box->isVisible());
        QCOMPARE(box->windowTitle(), QStringLiteral("Статистика"));
        QVERIFY2(box->x() >= w->x() + w->width() && box->y() == w->y(), qPrintable(QStringLiteral("%1 %2").arg(box->x()).arg(box->y())));
        QCOMPARE(box->minimumSize(), box->maximumSize());
        click(QStringLiteral("1 dat 2 dat"));
        box->activateWindow();
        QTRY_VERIFY(box->isActiveWindow());
        QTest::mouseClick(box->findChild<QPushButton *>(QStringLiteral("id%1").arg(IDC_BUTTON_RET)), Qt::LeftButton);
        QTRY_VERIFY(w->isActiveWindow() && w->hasFocus());

        triggerMenu(QStringLiteral("English"));                 // another one with the same numbers
        QCOMPARE(windows(), 1);
        QCOMPARE(w->statDialog()->windowTitle(), QStringLiteral("Statistics box"));
        QCOMPARE(numbers(), 2);
        triggerMenu(QStringLiteral("Standard"));
        QCOMPARE(windows(), 0);
        triggerMenu(QStringLiteral("Scientific"));
        QVERIFY(!w->control(IDC_BUTTON_AVE)->isEnabled());

        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        QCOMPARE(numbers(), 0);
        click(QStringLiteral("5 dat"));
        QTest::keyClick(w->statDialog(), Qt::Key_Escape);       // the user closes it
        QCOMPARE(windows(), 0);
        QVERIFY(!w->control(IDC_BUTTON_AVE)->isEnabled());
        QCOMPARE(calc_stat_count(), 0);
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        close();                                                // together with the main window
    }

    // nothing is left of what was shown before, and the keys go to the calculator again
    void rebuilding()
    {
        open(LAYOUT_CONVERSION);
        QCOMPARE(w->windowTitle(), QStringLiteral("Calc32"));
        w->activateWindow();
        QTRY_VERIFY(w->isActiveWindow());
        w->control(IDC_COMBO_FROM)->setFocus();
        triggerMenu(QStringLiteral("Инженерный"));
        QTRY_VERIFY(w->hasFocus());
        auto brooms = [this] {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            return w->findChildren<QWidget *>(QStringLiteral("id%1").arg(int(calc32::IDC_BUTTON_CLEAR_HISTORY))).size();
        };
        for (const char *item : { "Журнал", "English", "Bits", "Русский", "Обычный", "Инженерный" }) {
            triggerMenu(QString::fromUtf8(item));
            QCOMPARE(brooms(), 1);
        }
        QCOMPARE(w->control(calc32::IDC_BUTTON_CLEAR_HISTORY)->accessibleName(), QStringLiteral("Очистить журнал"));
        triggerMenu(QStringLiteral("Журнал"));
        QCOMPARE(brooms(), 0);

        // the menu of the display; there is something to paste or not
        auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
        QMenu *edit = w->menuBar()->actions().at(0)->menu();
        for (const char *text : { "", "5" }) {
            if (*text) QGuiApplication::clipboard()->setText(QLatin1String(text)); else QGuiApplication::clipboard()->clear();
            emit number->customContextMenuRequested(QPoint(5, 5));
            auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            QVERIFY(m && m->actions().size() == 2);
            QVERIFY(m->actions().at(0)->isEnabled());
            QCOMPARE(m->actions().at(1)->isEnabled(), *text != 0);
            m->close();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QVERIFY(w->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly).isEmpty());
            QGuiApplication::clipboard()->clear();
            if (!*text) QGuiApplication::clipboard()->setText(QStringLiteral("5"));                  // the other way round
            emit edit->aboutToShow();
            QCOMPARE(edit->actions().at(1)->isEnabled(), !*text);
        }

        // one of a group is chosen: a dot; the parts of the window are switched on and off: a tick
        int dots = 0, ticks = 0;
        for (QAction *a : w->menuBar()->findChildren<QAction *>()) {
            if (!a->isCheckable()) continue;
            const bool group = a->actionGroup() && a->actionGroup()->isExclusive();
            (group ? dots : ticks)++;
            if (a->text().contains(QLatin1String("Ctrl+H")) || a->text().contains(QLatin1String("Ctrl+B"))) QVERIFY(!group);
        }
        QCOMPARE(dots, int(themes().size()) + int(calc32::languages().size()) + 1 + calc32::scaleCount);
        QVERIFY(ticks > 3);

        // nothing piles up: every change of the number base left the old menus in the memory, a quarter of a megabyte
        using namespace calc32;
        const QList<QList<int>> rounds = {
            { IDC_RADIO_HEX, IDC_RADIO_DEC }, { IDM_HISTORY, IDM_HISTORY }, { IDM_EXPRESSION, IDM_EXPRESSION }, { IDM_BITS, IDM_BITS }, { IDM_VIEW_GROUP, IDM_VIEW_GROUP },
            { IDM_LANGUAGE_FIRST + 2, IDM_LANGUAGE_FIRST + 1 }, { IDM_THEME_FIRST + 1, IDM_THEME_FIRST + 2, IDM_THEME_FIRST },
            { IDM_VIEW_STANDARD, IDM_VIEW_CONVERSION, IDM_VIEW_RPN, IDM_VIEW_SCIENTIFIC }, { IDC_BUTTON_STA, IDC_BUTTON_1, IDC_BUTTON_DAT, IDM_VIEW_SCIENTIFIC } };
        for (const QList<int> &round : rounds) {
            auto objects = [&] {
                for (int id : round) app->command(id);
                QCoreApplication::processEvents();
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                return w->findChildren<QObject *>().size();
            };
            const auto first = objects();
            for (int i = 0; i < 5; i++) objects();
            QVERIFY2(objects() < first + 10, qPrintable(QStringLiteral("%1: %2 objects, then %3").arg(round[0]).arg(first).arg(objects())));     // Qt adds one or two
        }
    }

    // nothing overlaps and no label is cut off
    void layoutIsClean_data()
    {
        QTest::addColumn<int>("layout"); QTest::addColumn<QString>("language"); QTest::addColumn<int>("theme");
        for (int t = 0; t < int(themes().size()); t++) for (int l = 0; l <= LAYOUT_RPN; l++) for (const calc32::Language &language : calc32::languages())
            QTest::newRow(qPrintable(QStringLiteral("%1-%2-%3").arg(themes()[t].key).arg(l).arg(QString::fromStdString(language.code())))) << l << QString::fromStdString(language.code()) << t;
    }
    void layoutIsClean()
    {
        QFETCH(int, layout); QFETCH(QString, language); QFETCH(int, theme);
        open(layout, language.toStdString(), theme);
        app->command(calc32::IDM_BITS);                         // everything there is; the parts do not move each other
        QCoreApplication::processEvents();
        QList<QWidget *> all;
        for (QObject *o : w->centralWidget()->children()) {
            auto *c = qobject_cast<QWidget *>(o);
            if (!c || c->objectName().isEmpty() || !c->isVisible()) continue;
            QVERIFY2(w->centralWidget()->rect().contains(c->geometry()), qPrintable(c->objectName()));
            if (auto *b = qobject_cast<QAbstractButton *>(c)) {
                const int need = b->fontMetrics().horizontalAdvance(b->text()) + (qobject_cast<QPushButton *>(b) ? 4 : 18);
                QVERIFY2(need <= b->width(), qPrintable(QStringLiteral("text cut off: %1 (%2 > %3)").arg(b->text()).arg(need).arg(b->width())));
            }
            for (QWidget *p : all)
                QVERIFY2(!p->geometry().intersects(c->geometry()), qPrintable(p->objectName() + QLatin1Char(' ') + c->objectName()));
            all << c;
        }
        QVERIFY(all.size() > 20 + 64 + 8);
    }

    void longBinaryFits()
    {
        open(LAYOUT_SCIENTIFIC);
        click(QStringLiteral("hex 0 not bin"));
        core_set_grouping(1); app->command(IDC_BUTTON_FOCUS);
        auto *l = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
        QCOMPARE(l->text().remove(QLatin1Char(' ')).size(), 64);
        QVERIFY(l->fontMetrics().horizontalAdvance(l->text()) <= l->contentsRect().width());
        core_set_grouping(0);

        // a short number is large, a long one as large as there is room for
        for (int layout : { LAYOUT_STANDARD, LAYOUT_SCIENTIFIC }) {
            open(layout);
            l = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QCOMPARE(l->fontInfo().pixelSize(), 19);
            for (int digits = 1; digits <= 32; digits++) {
                click(QStringLiteral("8"));
                const int width = l->fontMetrics().horizontalAdvance(l->text()), room = l->contentsRect().width();
                QVERIFY2(width <= room && (l->fontInfo().pixelSize() == 19 || width > room * 8 / 10), qPrintable(QStringLiteral("%1 digits: %2 of %3").arg(digits).arg(width).arg(room)));
            }
            click(QStringLiteral("c"));
            QCOMPARE(l->fontInfo().pixelSize(), 19);
        }
    }

    // Linux usually lacks Tahoma, so Qt uses the system font; many of them are wider
    // As a desktop does it: its own font for these widgets, and the news for the window
    void fontOfTheDesktop(const QFont &font)
    {
        for (const char *kind : { "QPushButton", "QRadioButton", "QCheckBox", "QLabel", "QListView", "QMenuBar", "QMenu" }) QApplication::setFont(font, kind);
        QEvent changed(QEvent::ApplicationFontChange);
        QApplication::sendEvent(w, &changed);
        for (int i = 0; i < 3; i++) QCoreApplication::processEvents();
    }
    // KDE gives its new colours, style and fonts to the programs that are running: the calculator must look as before
    void newThemeOfTheDesktop()
    {
        const QFont font = QApplication::font();
        for (int theme : { Light, Dark, Classic }) {
            open(LAYOUT_SCIENTIFIC, "ru", theme);
            triggerMenu(QStringLiteral("Строка выражения"));
            click(QStringLiteral("1 / 3 ="));
            auto look = [this] { for (int i = 0; i < 3; i++) QCoreApplication::processEvents(); return w->grab().toImage(); };
            const QImage before = look();
            QApplication::setPalette(QPalette(theme == Dark ? Qt::white : Qt::black));
            QVERIFY(QApplication::palette().color(QPalette::Window) != QColor(colours[theme].window));
            QVERIFY(look() == before);
            for (const char *style : { "Windows", "Fusion" }) {
                QApplication::setStyle(QString::fromLatin1(style));
                QVERIFY2(look() == before, style);
            }
            QFont large = font;
            large.setPixelSize(20);
            fontOfTheDesktop(large);
            QCOMPARE(w->control(IDC_BUTTON_7)->fontInfo().pixelSize(), 13);
            QApplication::setStyle(QStringLiteral("Windows"));      // here the fonts of the classes are gone, too
            QVERIFY(look() == before);
        }
    }
    void textFitsInCommonFonts_data()
    {
        QTest::addColumn<QString>("family");
        for (const char *f : { "DejaVu Sans", "Noto Sans", "Liberation Sans", "Ubuntu", "FreeSans" }) QTest::newRow(f) << QString::fromLatin1(f);
    }
    void textFitsInCommonFonts()
    {
        QFETCH(QString, family);
        if (!QFontInfo(QFont(family)).family().startsWith(family)) QSKIP("font not installed");
        QStringList cut;
        for (int t = 0; t < int(themes().size()); t++) for (int l = 0; l <= LAYOUT_RPN; l++) for (const calc32::Language &language : calc32::languages()) for (int hex = 0; hex < (l == LAYOUT_SCIENTIFIC || l == LAYOUT_RPN ? 2 : 1); hex++) {
            open(l, language.code(), t);
            app->command(calc32::IDM_BITS);
            QCoreApplication::processEvents();
            QVERIFY(bit(63) && bit(63)->isVisible());
            QFont f = QApplication::font();
            f.setFamily(family);
            QApplication::setFont(f);
            if (hex) app->command(IDC_RADIO_HEX);
            for (const bool desktop : { false, true }) {        // the small letters of the program, then those of a desktop, which are too large
                if (desktop) { f.setPixelSize(20); fontOfTheDesktop(f); }
                for (auto *b : w->centralWidget()->findChildren<QAbstractButton *>()) {
                    if (!b->isVisible()) continue;
                    QStyleOptionButton option;
                    option.initFrom(b);
                    const bool radio = qobject_cast<QRadioButton *>(b), check = qobject_cast<QCheckBox *>(b);
                    const int need = b->fontMetrics().horizontalAdvance(b->text()) + (radio || check ? 0 : 4);
                    const int room = radio || check ? b->style()->subElementRect(radio ? QStyle::SE_RadioButtonContents : QStyle::SE_CheckBoxContents, &option, b).width() : b->width();
                    if (need > room) cut << QStringLiteral("%1 (%2 > %3)").arg(b->text()).arg(need).arg(room);
                }
                for (auto *lb : w->centralWidget()->findChildren<QLabel *>())
                    if (lb->fontMetrics().horizontalAdvance(lb->text()) > lb->width() || lb->fontMetrics().height() > lb->height()) cut << lb->text();
                const QMenuBar *menu = w->menuBar();
                if (menu->actionGeometry(menu->actions().last()).right() >= menu->width()) cut << menu->actions().last()->text();
            }
        }
        cut.removeDuplicates();
        QVERIFY2(cut.isEmpty(), qPrintable(cut.join(QStringLiteral("; "))));
    }

    static double luminance(QColor c)
    {
        auto f = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * f(c.redF()) + 0.7152 * f(c.greenF()) + 0.0722 * f(c.blueF());
    }
    static double contrast(QColor a, QColor b)
    {
        const double x = luminance(a), y = luminance(b);
        return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
    }

    // A file of shared/themes: a style and all colours for Qt, then rules that are about the look only
    void themeFiles()
    {
        QVERIFY(themes().size() >= 5);
        for (int i = 0; i < 3; i++) QCOMPARE(themes()[i].key, QLatin1String(colours[i].key));
        const QStringList allowed = { "background", "color", "border", "border-color", "border-radius", "border-style", "border-width",
            "border-top", "border-right", "border-bottom", "border-left", "font-weight" };
        const QStringList roles = { "digit", "operator", "equals", "function", "simple", "memory", "clear", "statistics", "bit", "bit-number", "field", "group", "indicator" };
        const QStringList block = { "base", "disabled-text", "highlight", "highlighted-text", "link", "name", "style", "text", "window" };
        const QStringList widgets = { "QPushButton", "QLabel", "QRadioButton", "QCheckBox", "QFrame", "QComboBox", "#expression" };
        for (const Theme &theme : themes()) {
            const QByteArray file = theme.key.toUtf8();
            QVERIFY2(!theme.name.isEmpty(), file);
            QVERIFY2(QStyleFactory::keys().contains(theme.style, Qt::CaseInsensitive), file);
            QString css = theme.css;
            css.remove(QRegularExpression(QStringLiteral("/\\*.*?\\*/"), QRegularExpression::DotMatchesEverythingOption));
            int rules = 0;
            QRegularExpressionMatchIterator found = QRegularExpression(QStringLiteral("([^{}]+)\\{([^{}]*)\\}")).globalMatch(css);
            while (found.hasNext()) {
                const QRegularExpressionMatch rule = found.next();
                const QString selectors = rule.captured(1).trimmed();
                QStringList properties;
                for (const QString &line : rule.captured(2).split(QLatin1Char(';'))) {
                    if (line.trimmed().isEmpty()) continue;
                    const QString property = line.section(QLatin1Char(':'), 0, 0).trimmed(), value = line.section(QLatin1Char(':'), 1).trimmed();
                    properties << property;
                    QVERIFY2(!value.isEmpty(), qPrintable(theme.key + QLatin1Char(' ') + line));
                    if (rules == 0) { if (property != QLatin1String("name") && property != QLatin1String("style")) QVERIFY2(QColor(value).isValid(), qPrintable(theme.key + QLatin1Char(' ') + line)); }
                    else QVERIFY2(allowed.contains(property), qPrintable(theme.key + QLatin1Char(' ') + line));
                }
                if (rules++ == 0) { QCOMPARE(selectors, QStringLiteral("Theme")); properties.sort(); QCOMPARE(properties, block); continue; }
                for (const QString &selector : selectors.split(QLatin1Char(','))) {
                    QVERIFY2(widgets.contains(selector.trimmed().section(QRegularExpression(QStringLiteral("[\\[:]")), 0, 0)), qPrintable(theme.key + QLatin1Char(' ') + selector));
                    const QRegularExpressionMatch role = QRegularExpression(QStringLiteral("role=\"(.*)\"")).match(selector);
                    if (role.hasMatch()) QVERIFY2(roles.contains(role.captured(1)), qPrintable(theme.key + QLatin1Char(' ') + selector));
                }
            }
            QVERIFY2(rules > 1 && css.count(QLatin1Char('{')) == rules && css.count(QLatin1Char('}')) == rules, file);
        }
    }

    // The places, the sizes and the fonts are the same in every theme, and every label can be read
    void themesOnlyColour()
    {
        int warnings = 0;
        static int *counter;
        counter = &warnings;
        const QtMessageHandler before = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &m) { if (m.contains(QLatin1String("tylesheet"), Qt::CaseInsensitive)) ++*counter; });
        for (int l = 0; l <= LAYOUT_RPN; l++) {
            QStringList first;
            for (int t = 0; t < int(themes().size()); t++) {
                open(l, "ru", t);
                for (int id : { calc32::IDM_EXPRESSION, calc32::IDM_BITS, calc32::IDM_HISTORY }) app->command(id);
                QCoreApplication::processEvents();
                QStringList places;
                for (const QWidget *c : w->centralWidget()->findChildren<QWidget *>()) {
                    if (c->objectName().isEmpty() || !c->objectName().startsWith(QLatin1String("id"))) continue;
                    const QRect r = c->geometry();
                    places << QStringLiteral("%1: %2 %3 %4 %5, %6").arg(c->objectName()).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()).arg(c->fontInfo().pixelSize());
                }
                QVERIFY(places.size() > 30);
                if (t == 0) first = places;
                QCOMPARE(places, first);
                for (QPushButton *b : w->centralWidget()->findChildren<QPushButton *>()) {
                    if (!b->isEnabled() || b->isCheckable() || b->text().isEmpty()) continue;
                    const QImage button = large(b);
                    const QRect inside = button.rect().adjusted(16, 16, -16, -16);
                    const QColor back = button.pixelColor(inside.topLeft()), text = ink(button.copy(inside), back);
                    QVERIFY2(contrast(text, back) > 2, qPrintable(themes()[t].key + QLatin1Char(' ') + b->text() + QLatin1Char(' ') + text.name() + back.name()));
                }
            }
        }
        qInstallMessageHandler(before);
        QCOMPARE(warnings, 0);
    }

    // Modern light has a bold number, and it is not cut off; the next theme must not keep it
    void boldNumber()
    {
        int modern = -1;
        for (int t = 0; t < int(themes().size()); t++) if (themes()[t].key == QLatin1String("modern-light")) modern = t;
        QVERIFY(modern >= 0);
        for (const bool line : { false, true }) for (int l = 0; l < 3; l++) {
            open(l, "ru", modern);
            if (line) app->command(calc32::IDM_EXPRESSION);
            auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QVERIFY(number->font().bold());
            const int size = number->fontInfo().pixelSize();
            app->command(calc32::IDM_THEME_FIRST + Light);
            QVERIFY(!number->font().bold());
            QCOMPARE(number->fontInfo().pixelSize(), size);
            app->command(calc32::IDM_THEME_FIRST + modern);
            QVERIFY(number->font().bold());
            click(QStringLiteral("1 / 3 neg = / 1 0 0 0 0 0 0 0 ="));
            QVERIFY(lcd().size() >= 36);                                    // as long as a number can be
            QVERIFY(number->font().bold() && number->fontMetrics().horizontalAdvance(number->text()) <= number->contentsRect().width() - 2 * number->margin());
        }
    }

    // every group of buttons has a name of its own for the style sheets
    void groupsOfButtons()
    {
        open(LAYOUT_SCIENTIFIC);
        const struct { int id; const char *role; } table[] = { { IDC_BUTTON_7, "digit" }, { IDC_BUTTON_F, "digit" }, { IDC_BUTTON_MULT, "operator" }, { IDC_BUTTON_EQU, "equals" },
            { IDC_BUTTON_SIN, "function" }, { IDC_BUTTON_PI, "simple" }, { IDC_BUTTON_MP, "memory" }, { IDC_BUTTON_CANC, "clear" }, { IDC_BUTTON_AVE, "statistics" } };
        for (const auto &t : table) QCOMPARE(w->control(t.id)->property("role").toString(), QLatin1String(t.role));
        triggerMenu(QStringLiteral("Биты числа"));
        QCOMPARE(bit(5)->property("role").toString(), QStringLiteral("bit"));
        int numbers = 0;
        for (const QLabel *l : w->centralWidget()->findChildren<QLabel *>()) numbers += l->property("role").toString() == QLatin1String("bit-number");
        QCOMPARE(numbers, 8);
        QCOMPARE(w->control(IDC_TEXT_OUTPUT)->property("role").toString(), QStringLiteral("field"));
        QCOMPARE(w->control(IDC_TEXT_MEMORY)->property("role").toString(), QStringLiteral("indicator"));
        triggerMenu(QStringLiteral("Строка выражения"));                // then the frame around both is the field
        QVERIFY(w->control(IDC_TEXT_OUTPUT)->property("role").isNull() && w->control(IDC_TEXT_OUTPUT)->parentWidget()->property("role").toString() == QLatin1String("field"));
        triggerMenu(QStringLiteral("Журнал"));
        QCOMPARE(w->control(calc32::IDC_LIST_HISTORY)->property("role").toString(), QStringLiteral("field"));
        int groups = 0;
        for (const QFrame *f : w->centralWidget()->findChildren<QFrame *>()) groups += f->property("role").toString() == QLatin1String("group");
        QCOMPARE(groups, 3);
        open(LAYOUT_CONVERSION);
        QCOMPARE(w->control(IDC_BUTTON_CONVERT)->property("role").toString(), QString());
    }

    // the menu switches themes on the fly, the choice is saved, the displayed number is kept
    void themeSwitching()
    {
        open(LAYOUT_SCIENTIFIC);
        click(QStringLiteral("42"));
        auto displayFont = [this] { return w->control(IDC_TEXT_OUTPUT)->fontInfo().pixelSize(); };
        const int font = displayFont();
        for (int t : { Dark, Classic, Light, Dark }) {
            const Colours &theme = colours[t];
            QAction *found = nullptr;
            for (QAction *a : w->menuBar()->findChildren<QAction *>())
                if (a->text() == QString::fromUtf8((*calc32::findLanguage("ru"))(std::string("theme.") + theme.key).c_str())) found = a;
            QVERIFY(found);
            found->trigger();
            QCoreApplication::processEvents();
            QCOMPARE(QApplication::palette().color(QPalette::Window), QColor(theme.window));
            QVERIFY(found->isChecked());
            QCOMPARE(QSettings().value(QStringLiteral("theme")).toString(), QLatin1String(theme.key));
            QCOMPARE(lcd(), QStringLiteral("42,"));
            QCOMPARE(displayFont(), font);
        }
    }

    // the window grows to the right, everything else stays; the keys go to the calculator, not to the list
    void historyPanel()
    {
        for (int theme : { Light, Dark, Classic }) for (int l = 0; l < 3; l++) {
            open(l, "ru", theme);
            const QSize closed = w->size();
            const QRect digit = w->control(IDC_BUTTON_7)->geometry();
            QTest::keyClicks(w, QStringLiteral("12+30"));
            QTest::keyClick(w, Qt::Key_Return);
            QTest::keyClick(w, Qt::Key_H, Qt::ControlModifier);
            QCoreApplication::processEvents();
            QVERIFY(w->width() > closed.width());
            QCOMPARE(w->height(), closed.height());
            QCOMPARE(w->control(IDC_BUTTON_7)->geometry(), digit);
            auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
            QVERIFY(list && list->isVisible());
            QCOMPARE(list->count(), 1);
            QCOMPARE(list->item(0)->text(), QStringLiteral("12 + 30 =\n42"));
            const QImage field = list->grab().toImage();
            const QColor back(colours[theme].base);
            if (theme != Classic)                                   // the frame of the list; in Classic it is two pixels wide, and the outer one is white
                for (Qt::Edge side : { Qt::RightEdge, Qt::BottomEdge }) QVERIFY(atTheEnd(field, side) != QList<QColor>({ back, back }));

            QWidget *broom = w->control(calc32::IDC_BUTTON_CLEAR_HISTORY);
            const QRect place(broom->mapTo(w, QPoint(0, 0)), broom->size());
            QVERIFY(broom->isVisible() && broom->isEnabled());
            QCOMPARE(place.bottom(), w->menuBar()->geometry().bottom());        // next to the list, not to the title of the window
            QVERIFY(w->menuBar()->geometry().contains(place));      // in the menu bar, above the list, not over the menus
            QCOMPARE(place.right(), QRect(list->mapTo(w, QPoint(0, 0)), list->size()).right());
            for (const QAction *a : w->menuBar()->actions()) QVERIFY(!w->menuBar()->actionGeometry(const_cast<QAction *>(a)).intersects(place));
            QCOMPARE(broom->toolTip(), QStringLiteral("Очистить журнал"));
            const QImage drawn = broom->grab().toImage().convertToFormat(QImage::Format_RGB32);
            int ink = 0;                                            // the picture is there and does not touch the edges
            for (int y = 0; y < drawn.height(); y++) for (int x = 0; x < drawn.width(); x++) {
                const bool differs = qAbs(qGray(drawn.pixel(x, y)) - qGray(drawn.pixel(0, 0))) > 60;
                ink += differs;
                QVERIFY(!differs || (x > 0 && y > 0 && x < drawn.width() - 1 && y < drawn.height() - 1));
            }
            QVERIFY(ink > 20);

            for (int i = 0; i < 8; i++) { QTest::keyClicks(w, QStringLiteral("1/3")); QTest::keyClick(w, Qt::Key_Return); }
            QCOMPARE(list->count(), 9);
            QCoreApplication::processEvents();                      // the list is laid out later
            QVERIFY(list->verticalScrollBar()->maximum() > 0);
            QCOMPARE(list->verticalScrollBar()->value(), 0);        // the newest is in sight
            QVERIFY(list->visualItemRect(list->item(0)).height() <= list->visualItemRect(list->item(8)).height()); // 32 digits: one line

            list->scrollToBottom();
            const QPoint last = list->visualItemRect(list->item(8)).center();
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, last);
            QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, last);
            QCOMPARE(lcd(), QStringLiteral("42,"));
            QTest::keyClicks(w->focusWidget() ? w->focusWidget() : w, QStringLiteral("+1"));
            QTest::keyClick(w, Qt::Key_Return);
            QCOMPARE(lcd(), QStringLiteral("43,"));
            QVERIFY(!list->hasFocus());

            QTest::mouseClick(w->control(calc32::IDC_BUTTON_CLEAR_HISTORY), Qt::LeftButton);
            QCOMPARE(list->count(), 0);
            QVERIFY(!broom->isEnabled());
            QVERIFY(!broom->hasFocus());
            QTest::keyClick(w, Qt::Key_H, Qt::ControlModifier);
            QCoreApplication::processEvents();
            QCOMPARE(w->size(), closed);
            QVERIFY(!w->control(calc32::IDC_BUTTON_CLEAR_HISTORY));
            QVERIFY(!w->menuBar()->cornerWidget() || !w->menuBar()->cornerWidget()->isVisible());
            QCOMPARE(lcd(), QStringLiteral("43,"));
        }
    }

    // KDE has a font of its own for lists and for menus, and sets it after ours: 11 pixels were drawn, but 13 measured
    void fontsOfTheDesktop()
    {
        open(LAYOUT_SCIENTIFIC, "ru");
        const QFont lists = QApplication::font("QAbstractItemView"), menus = QApplication::font("QMenuBar");
        QFont large = QApplication::font();
        large.setPixelSize(16);
        QApplication::setFont(large, "QAbstractItemView");
        QApplication::setFont(large, "QMenuBar");
        triggerMenu(QStringLiteral("Журнал"));
        click(QStringLiteral("2 + 3 = 1 / 3 = / 3 ="));
        QCoreApplication::processEvents();
        auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
        const int newest = list->visualItemRect(list->item(0)).height(), simple = list->visualItemRect(list->item(2)).height();
        const int font = QFontInfo(list->font()).pixelSize();
        QWidget *broom = w->control(calc32::IDC_BUTTON_CLEAR_HISTORY);
        const int bottom = broom->mapTo(w, QPoint(0, broom->height() - 1)).y(), bar = w->menuBar()->geometry().bottom();
        QApplication::setFont(lists, "QAbstractItemView");
        QApplication::setFont(menus, "QMenuBar");
        QCOMPARE(font, QFontInfo(QApplication::font()).pixelSize());
        QVERIFY2(newest <= simple, qPrintable(QStringLiteral("%1 %2").arg(newest).arg(simple)));        // 0,33333333333333333333333333333333 / 3 =
        QCOMPARE(bottom, bar);

        // the places in the window have fixed sizes: larger letters would be cut off, smaller ones are taken as they are
        for (int size : { 9, 13, 14, 30 }) {
            large.setPixelSize(size);
            fontOfTheDesktop(large);
            for (int id : { IDC_BUTTON_7, IDC_RADIO_HEX, IDC_CHECK_INV, IDC_TEXT_MEMORY }) QCOMPARE(w->control(id)->fontInfo().pixelSize(), qMin(size, 13));
            QCOMPARE(w->menuBar()->fontInfo().pixelSize(), qMin(size, 13));
        }
        fontOfTheDesktop(QApplication::font());
    }

    // the result of the chosen entry is copied, with Ctrl+C and with the menu; the highlight shows what
    void copyFromHistory()
    {
        for (int l = 0; l < 3; l++) {
            open(l, "ru");
            triggerMenu(QStringLiteral("Журнал"));
            auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
            auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            auto place = [&](int i) { return list->visualItemRect(list->item(i)).center(); };
            auto copied = [&] { QTest::keyClick(w, Qt::Key_C, Qt::ControlModifier); return QGuiApplication::clipboard()->text(); };
            click(QStringLiteral("1 / 3 = 5 0 0 0 * 5 0 0 0 = 2 + 5 ="));
            QCoreApplication::processEvents();
            QCOMPARE(list->count(), 3);
            QCOMPARE(copied(), QStringLiteral("7"));
            const QString grouped = list->item(1)->text().section(QLatin1Char('\n'), 1, 1);

            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(2));
            QCOMPARE(copied(), QStringLiteral("0,") + QString(32, QLatin1Char('3')));
            QCOMPARE(lcd(), QStringLiteral("7,"));              // the number on the display stays
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(1));
            QCOMPARE(copied(), grouped);

            // of the display and the history only one is highlighted
            QTest::mouseDClick(number, Qt::LeftButton);
            QCOMPARE(copied(), QStringLiteral("7"));
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(1));
            QVERIFY(!number->hasSelectedText());
            QCOMPARE(copied(), grouped);

            QTest::mousePress(number, Qt::RightButton);         // before the menu of the display
            QCOMPARE(copied(), QStringLiteral("7"));
            QTest::mouseRelease(number, Qt::RightButton);
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(1));
            triggerMenu(QStringLiteral("Строка выражения"));
            QCoreApplication::processEvents();
            QCOMPARE(copied(), QStringLiteral("7"));            // the window was built again
            list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
            number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(1));
            QCOMPARE(copied(), grouped);
            QTest::mousePress(expression(), Qt::RightButton);
            QCOMPARE(copied(), QStringLiteral("7"));
            QTest::mouseRelease(expression(), Qt::RightButton);

            // the menu: of the entry under the mouse
            auto rightClick = [&](const QPoint &p) {
                QTest::mousePress(list->viewport(), Qt::RightButton, {}, p);
                QContextMenuEvent e(QContextMenuEvent::Mouse, p, list->viewport()->mapToGlobal(p));
                QApplication::sendEvent(list->viewport(), &e);
                QTest::mouseRelease(list->viewport(), Qt::RightButton, {}, p);
                return qobject_cast<QMenu *>(QApplication::activePopupWidget());
            };
            QMenu *m = rightClick(place(2));
            QVERIFY(m && m->actions().size() == 1);
            QVERIFY(m->actions()[0]->text().contains(QStringLiteral("опировать")));
            m->actions()[0]->trigger();
            m->close();
            QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("0,") + QString(32, QLatin1Char('3')));
            QCoreApplication::processEvents();
            QVERIFY(!rightClick(QPoint(20, list->viewport()->height() - 3)));       // no entry there

            // the calculation goes on: Ctrl+C copies the display again
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(2));
            QTest::keyClicks(w, QStringLiteral("42"));
            QCOMPARE(list->selectedItems().size(), 0);
            QCOMPARE(copied(), QStringLiteral("42"));
            QTest::keyClick(w, Qt::Key_V, Qt::ControlModifier);
            QCOMPARE(lcd(), QStringLiteral("42,"));
            QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, place(1));
            QCOMPARE(copied(), grouped);

            if (l != LAYOUT_SCIENTIFIC) continue;               // a long number is one number, not two lines
            click(QStringLiteral("hex 0 not bin or 1 ="));
            QCoreApplication::processEvents();
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place(0));
            QCOMPARE(copied(), QString(64, QLatin1Char('1')));
        }
    }

    // 32 digits, the sign, the comma and an exponent are on one line, with the scroll bar and without it
    void historyNumbers()
    {
        for (int theme : { Light, Dark, Classic }) {
            open(LAYOUT_SCIENTIFIC, "ru", theme);
            triggerMenu(QStringLiteral("Журнал"));
            auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
            auto height = [&](int i) { return list->visualItemRect(list->item(i)).height(); };
            click(QStringLiteral("2 + 3 ="));
            QCoreApplication::processEvents();
            const int line = height(0);
            for (const bool bar : { false, true }) {
                for (const char *keys : { "1 / 3 =", "2 / 3 neg =", "1 exp 3 4 neg / 3 neg =", "1.602176634 exp 1 9 neg * 100 =" }) {
                    if (!bar) click(QStringLiteral("c"));
                    if (!bar) QTest::mouseClick(w->control(calc32::IDC_BUTTON_CLEAR_HISTORY), Qt::LeftButton);
                    click(QString::fromLatin1(keys));
                    QCoreApplication::processEvents();
                    if (!bar) QCOMPARE(list->verticalScrollBar()->maximum(), 0);
                    QVERIFY2(height(0) <= line, qPrintable(list->item(0)->text()));
                }
                for (int i = 0; i < 10; i++) click(QStringLiteral("2 + 3 ="));
                QCoreApplication::processEvents();
                QVERIFY(list->verticalScrollBar()->maximum() > 0);
            }
            click(QStringLiteral("hex 0 not bin or 1 ="));      // 64 digits do not fit, but nothing is cut off
            QCoreApplication::processEvents();
            QVERIFY(height(0) > line);
            const QImage image = list->viewport()->grab(list->visualItemRect(list->item(0))).toImage();
            const int bottom = image.height() - int(4 * image.devicePixelRatio());
            for (int y = bottom; y < image.height(); y++) for (int x = 0; x < image.width(); x++) QCOMPARE(image.pixelColor(x, y), image.pixelColor(0, 0));
        }
    }

    // a very long expression takes three lines in the history, the tool tip has all of it
    void longHistory()
    {
        open(LAYOUT_STANDARD);
        triggerMenu(QStringLiteral("Журнал"));
        auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
        auto height = [&] { QCoreApplication::processEvents(); return list->visualItemRect(list->item(0)).height(); };
        const int line = QFontMetrics(list->font()).height();
        int one = 0;
        for (int numbers : { 2, 20, 30, 60, 200 }) {            // 11 characters each: one line, about 5, 8, 15, 50
            QString typed = QStringLiteral("12345678");
            for (int i = 1; i < numbers; i++) typed += QStringLiteral("+12345678");
            QTest::keyClicks(w, typed);
            QTest::keyClick(w, Qt::Key_Return);
            QCOMPARE(list->item(0)->text().section(QLatin1Char('\n'), 1, 1), QString::number(12345678LL * numbers));
            if (!one) one = height();
            QCOMPARE(height(), numbers == 2 ? one : one + 2 * line);
            if (numbers < 90) QCOMPARE(list->item(0)->toolTip().count(QStringLiteral("12345678")), numbers);
        }
        const QImage drawn = list->viewport()->grab(list->visualItemRect(list->item(0))).toImage();     // the third line ends with "..."
        QVERIFY(!drawn.isNull());
    }

    // an entry of the history as it is drawn: the expression small and pale, the result large, both at the right edge; the chosen one has other colours
    void drawnHistory()
    {
        for (int theme : { Light, Dark, Classic }) {
            open(LAYOUT_STANDARD, "ru", theme);
            const Colours &t = colours[theme];
            triggerMenu(QStringLiteral("Журнал"));
            auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
            for (const bool scrollBar : { false, true }) {
                for (int i = 0; i < (scrollBar ? 12 : 2); i++) click(QStringLiteral("88 + 88 ="));
                QCoreApplication::processEvents();
                QCOMPARE(list->verticalScrollBar()->maximum() > 0, scrollBar);
                for (const bool chosen : { false, true }) {
                    list->clearSelection();
                    const QRect place = list->visualItemRect(list->item(0));
                    if (chosen) QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place.center());
                    const int edge = 2;                                         // the frame of the list can get into the outer pixels
                    const QImage image = list->grab(place.translated(list->viewport()->pos()).adjusted(edge, edge, -edge, -edge)).toImage();
                    const QColor back = pixel(image, 2, 2);
                    QCOMPARE(back, QColor(chosen ? t.highlight : t.base));
                    // the lines of the text: from, to
                    QList<QPair<int, int>> lines;
                    int right = 0, left = image.width();
                    for (int y = 0; y < image.height(); y++) {
                        bool text = false;
                        for (int x = 0; x < image.width(); x++) if (image.pixelColor(x, y) != back) { text = true; right = qMax(right, x); left = qMin(left, x); }
                        if (text && (lines.isEmpty() || lines.last().second < y - 1)) lines << qMakePair(y, y);
                        else if (text) lines.last().second = y;
                    }
                    QCOMPARE(lines.size(), 2);
                    const double ratio = image.devicePixelRatio();
                    QVERIFY(lines[0].first >= (4 - edge) * ratio && image.height() - 1 - lines[1].second >= (4 - edge) * ratio);    // nothing is cut off
                    const int margin = edge + int((image.width() - 1 - right) / ratio);
                    QVERIFY2(margin >= 5 && margin <= 9, qPrintable(QString::number(margin)));
                    QVERIFY(left > image.width() / 3);
                    QVERIFY(lines[1].second - lines[1].first > (lines[0].second - lines[0].first) * 5 / 4);     // the result is larger
                    const QColor small = ink(image.copy(0, 0, image.width(), lines[0].second + 1), back), large = ink(image.copy(0, lines[1].first, image.width(), image.height() - lines[1].first), back);
                    QVERIFY2(contrast(large, back) > contrast(small, back) * 1.1 && contrast(small, back) > 2.5, qPrintable(large.name() + small.name()));
                    QVERIFY(contrast(large, QColor(chosen ? t.highlightText : t.text)) < 1.5);
                }
            }
            // a new entry is in sight, wherever the list was
            list->scrollToBottom();
            QVERIFY(list->verticalScrollBar()->value() > 0);
            click(QStringLiteral("2 + 3 ="));
            QCOMPARE(list->verticalScrollBar()->value(), 0);
        }
    }

    // How much is left free on both sides of the text in a label
    static QPair<double, double> freeColumns(QLabel *label)
    {
        const QImage image = label->grab(label->contentsRect().adjusted(1, 1, -1, -1)).toImage();     // at 150% the border can get into the outer pixels
        const QColor back = image.pixelColor(0, 0);
        int first = image.width(), last = -1;
        for (int x = 0; x < image.width(); x++) for (int y = 0; y < image.height(); y++)
            if (image.pixelColor(x, y) != back) { first = qMin(first, x); last = x; }
        return qMakePair(1 + first / image.devicePixelRatio(), 1 + (image.width() - 1 - last) / image.devicePixelRatio());
    }
    // The colour in the middle of a point, at any scale
    static QColor pixel(const QImage &image, int x, int y)
    {
        return image.pixelColor(int((x + 0.5) * image.devicePixelRatio()), int((y + 0.5) * image.devicePixelRatio()));
    }
    // The colours of the last two pixels of a widget, in the middle of this side: a line there must not be covered at any scale
    static QList<QColor> atTheEnd(const QImage &image, Qt::Edge side)
    {
        const QPoint middle = image.rect().center(), last(image.width() - 1, image.height() - 1);
        if (side == Qt::BottomEdge) return { image.pixelColor(middle.x(), last.y()), image.pixelColor(middle.x(), last.y() - 1) };
        return { image.pixelColor(last.x(), middle.y()), image.pixelColor(last.x() - 1, middle.y()) };
    }
    QLabel *expression() const { return w->centralWidget()->findChild<QLabel *>(QStringLiteral("expression")); }
    void triggerMenu(const QString &start)
    {
        for (QAction *a : w->menuBar()->findChildren<QAction *>())
            if (a->text().remove(QLatin1Char('&')).startsWith(start)) { a->trigger(); QCoreApplication::processEvents(); return; }
        QFAIL(qPrintable(start));
    }

    QWidget *stack() const
    {
        for (QWidget *c : w->centralWidget()->findChildren<QWidget *>()) if (dynamic_cast<StackLines *>(c)) return c;
        return nullptr;
    }
    // three lines above the number, in one field with it; the names at the left edge, the numbers one above the other at the right one
    void stackLines()
    {
        for (int theme : { Light, Dark, Classic }) {
            open(LAYOUT_SCIENTIFIC, "ru", theme);
            QVERIFY(!stack());
            const QSize plain = w->size();
            const QRect digit = w->control(IDC_BUTTON_7)->geometry();
            triggerMenu(QStringLiteral("Инженерный RPN"));
            QTRY_COMPARE(w->size(), plain + QSize(0, 55));
            QCOMPARE(w->control(IDC_BUTTON_7)->geometry(), digit.translated(0, 55));
            QTest::keyClicks(w, QStringLiteral("888"));
            for (int i = 0; i < 3; i++) QTest::keyClick(w, Qt::Key_Return);
            QCoreApplication::processEvents();
            QWidget *lines = stack();
            auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QVERIFY(lines && lines->isVisible());
            QCOMPARE(lines->accessibleName(), QStringLiteral("T = 888; Z = 888; Y = 888"));
            QCOMPARE(lines->parentWidget(), number->parentWidget());
            QVERIFY(lines->parentWidget()->rect().contains(lines->geometry() | number->geometry()));
            QVERIFY(lines->geometry().bottom() < number->geometry().top());
            QVERIFY(number->fontMetrics().height() <= number->contentsRect().height());

            const QImage field = lines->parentWidget()->grab().toImage();
            const QColor back(colours[theme].base);
            const int line = lines->height() / 3;
            auto ink = [&](QRect part) {                        // where something is drawn; the largest contrast there
                QRect found;
                double strong = 0;
                for (int y = part.top(); y <= part.bottom(); y++) for (int x = part.left(); x <= part.right(); x++) {
                    const double c = contrast(pixel(field, x, y), back);
                    strong = qMax(strong, c);
                    if (c > 1.5) found |= QRect(x, y, 1, 1);
                }
                return qMakePair(found, strong);
            };
            QRect last;
            for (int i = 0; i < 3; i++) {
                const QRect place(lines->x(), lines->y() + i * line, lines->width(), line);
                const auto name = ink(QRect(place.topLeft(), QSize(18, line))), value = ink(place.adjusted(18, 0, 0, 0));
                QVERIFY(!name.first.isEmpty() && name.second >= 4 && name.first.left() - place.left() < 4);
                QVERIFY(!value.first.isEmpty() && value.second >= 4.5 && place.right() - value.first.right() < 4);
                QVERIFY(value.first.top() > place.top() && value.first.bottom() < place.bottom());      // nothing is cut off
                if (i) QVERIFY(qAbs(value.first.left() - last.left()) <= 1);
                last = value.first;
            }
            // the mouse does the same there as on the number
            app->command(calc32::IDM_HISTORY);
            QCoreApplication::processEvents();
            lines = stack();
            number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QTest::keyClicks(w, QStringLiteral("+"));
            auto *history = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
            QCOMPARE(history->count(), 1);
            QTest::mouseClick(history->viewport(), Qt::LeftButton, {}, history->visualItemRect(history->item(0)).center());
            QCOMPARE(history->selectedItems().size(), 1);
            QTest::mouseClick(lines, Qt::LeftButton);
            QVERIFY(history->selectedItems().isEmpty());
            QContextMenuEvent rightButton(QContextMenuEvent::Mouse, QPoint(3, 3), lines->mapToGlobal(QPoint(3, 3)));
            QApplication::sendEvent(lines, &rightButton);
            auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            QVERIFY(m && m->actions().size() == 2);
            QVERIFY((m->pos() - lines->mapToGlobal(QPoint(3, 3))).manhattanLength() < 5);
            m->close();
            app->command(calc32::IDM_HISTORY);
            QCoreApplication::processEvents();
            lines = stack();

            // 64 digits fit, too, and the name is still there
            triggerMenu(QStringLiteral("Двоичный"));
            app->command(IDC_BUTTON_CANC);
            app->command(IDC_BUTTON_NOT);
            app->command(IDC_BUTTON_EQU);
            QCoreApplication::processEvents();
            QVERIFY(lines->accessibleName().endsWith(QString(64, QLatin1Char('1'))));
            const QImage bits = lines->parentWidget()->grab().toImage();
            for (int y = 0; y < line; y++) QCOMPARE(pixel(bits, lines->x() + 15, lines->geometry().bottom() - y), back);
            triggerMenu(QStringLiteral("Обычный"));
            QVERIFY(!stack());
        }
    }

    // the window gets higher, everything below the display moves down, the number stays as large as it was
    void expressionLine()
    {
        for (int theme : { Light, Dark, Classic }) for (int l = 0; l < 3; l++) {
            open(l, "ru", theme);
            const QSize plain = w->size();
            const QRect digit = w->control(IDC_BUTTON_7)->geometry();
            QTest::keyClicks(w, QStringLiteral("12+3"));
            const int font = w->control(IDC_TEXT_OUTPUT)->fontInfo().pixelSize();
            const QImage classic = w->control(IDC_TEXT_OUTPUT)->grab().toImage();
            QVERIFY(!expression());                             // the classic look by default
            QTest::keyClick(w, Qt::Key_E, Qt::ControlModifier);
            QCoreApplication::processEvents();
            QTRY_COMPARE(w->size(), plain + QSize(0, 16));
            QCOMPARE(w->control(IDC_BUTTON_7)->geometry(), digit.translated(0, 16));
            auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QLabel *line = expression();
            QVERIFY(line && line->isVisible() && number->isVisible());
            QCOMPARE(line->text(), QStringLiteral("12 + 3"));
            QCOMPARE(lcd(), QStringLiteral("3,"));
            QCOMPARE(number->fontInfo().pixelSize(), font);
            QCOMPARE(line->fontInfo().pixelSize(), 12);

            // both in one field, not over each other, and no letter is cut off
            QCOMPARE(line->parentWidget(), number->parentWidget());
            QVERIFY(line->parentWidget()->rect().contains(line->geometry() | number->geometry()));
            const QImage both = line->parentWidget()->grab().toImage();
            QCOMPARE(pixel(both, 0, 10), pixel(classic, 0, 10));                                            // the same frame
            QVERIFY(atTheEnd(both, Qt::BottomEdge).contains(pixel(classic, 20, line->parentWidget()->height() - 17)));
            QVERIFY(line->geometry().bottom() < number->geometry().top());
            QVERIFY(line->fontMetrics().height() <= line->contentsRect().height());
            QVERIFY(number->fontMetrics().height() <= number->contentsRect().height());
            const double lineEnd = line->geometry().right() - freeColumns(line).second;
            const double numberEnd = number->geometry().right() - freeColumns(number).second;
            QVERIFY2(qAbs(lineEnd - numberEnd) <= 2, qPrintable(QStringLiteral("%1 %2").arg(lineEnd).arg(numberEnd)));     // one above the other

            // the thin line below it, and colours that can be read: also after another theme
            for (int t : { theme, (theme + 1) % 3, theme }) {
                app->command(calc32::IDM_THEME_FIRST + t);
                QCoreApplication::processEvents();
                const QImage field = line->parentWidget()->grab().toImage();
                const QColor back(colours[t].base), text = line->palette().color(line->foregroundRole());
                QCOMPARE(pixel(field, 20, number->y() + 5), back);
                QCOMPARE(pixel(field, number->x(), number->y() + 5), back);                                 // no frame inside the frame
                QCOMPARE(pixel(field, 20, line->geometry().top()), back);
                const QColor border = pixel(field, 20, line->geometry().bottom());
                QVERIFY2(contrast(border, back) > 1.2, qPrintable(border.name()));
                QVERIFY2(contrast(text, back) >= 4.5, qPrintable(text.name()));
                QCOMPARE(line->fontInfo().pixelSize(), 12);
                QCOMPARE(line->text(), QStringLiteral("12 + 3"));
            }

            // the keys and the right button work as before
            QTest::keyClick(w, Qt::Key_Return);
            QCOMPARE(line->text(), QStringLiteral("12 + 3 ="));
            QCOMPARE(lcd(), QStringLiteral("15,"));
            for (QLabel *part : { line, number }) {
                QContextMenuEvent rightButton(QContextMenuEvent::Mouse, QPoint(3, 3), part->mapToGlobal(QPoint(3, 3)));
                QApplication::sendEvent(part, &rightButton);
                auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                QVERIFY(m && m->actions().size() == 2);
                QVERIFY((m->pos() - part->mapToGlobal(QPoint(3, 3))).manhattanLength() < 5);
                m->close();
            }
            QTest::mouseDClick(number, Qt::LeftButton);
            QCOMPARE(number->selectedText(), QStringLiteral("15,"));

            QTest::keyClick(w, Qt::Key_E, Qt::ControlModifier);
            QCoreApplication::processEvents();
            QVERIFY(!expression());
            QTRY_COMPARE(w->size(), plain);
            QCOMPARE(w->control(IDC_BUTTON_7)->geometry(), digit);
            QCOMPARE(lcd(), QStringLiteral("15,"));
        }
    }

    // the end of a long expression is in sight, the tool tip has all of it
    void longExpression()
    {
        open(LAYOUT_STANDARD);
        triggerMenu(QStringLiteral("Строка выражения"));
        QLabel *line = expression();
        QVERIFY(line);
        QString typed;
        bool cut = false;
        for (int i = 10; i < 40; i++) {
            const QString next = QString::number(i);
            QTest::keyClicks(w, (i > 10 ? QStringLiteral("+") : QString()) + next);
            typed += (i > 10 ? QStringLiteral(" + ") : QString()) + next;
            QVERIFY(line->fontMetrics().horizontalAdvance(line->text()) <= line->contentsRect().width());
            QVERIFY(line->text().endsWith(next));
            if (line->text() == typed) {
                QVERIFY(!cut);
                QVERIFY(line->toolTip().isEmpty());
            } else {
                cut = true;
                QVERIFY(line->text().startsWith(QChar(0x2026)));                // ...
                QVERIFY(typed.endsWith(line->text().mid(1)));
                QVERIFY(line->text().size() > 25);
                QVERIFY(line->toolTip().contains(typed));
                QVERIFY2(freeColumns(line).first > 0, qPrintable(line->text()));                 // the dots are whole
            }
        }
        QVERIFY(cut);
        QTest::keyClick(w, Qt::Key_Escape);
        QCOMPARE(line->text(), QString());
        QVERIFY(line->toolTip().isEmpty());
    }

    // with the history, and the longest numbers there are
    void expressionWithHistory()
    {
        open(LAYOUT_SCIENTIFIC, "ru", Dark);
        const QSize plain = w->size();
        triggerMenu(QStringLiteral("Журнал"));
        QTRY_COMPARE(w->size(), plain + QSize(291, 0));
        triggerMenu(QStringLiteral("Строка выражения"));
        QTRY_COMPARE(w->size(), plain + QSize(291, 16));
        auto *list = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
        QCOMPARE(list->geometry().top(), expression()->parentWidget()->geometry().top());
        click(QStringLiteral("( ( 2 + 3 ) + 4 ) * 2 ="));
        QCOMPARE(expression()->text(), QStringLiteral("((2 + 3) + 4) * 2 ="));
        QCOMPARE(list->item(0)->text(), expression()->text() + QStringLiteral("\n18"));
        triggerMenu(QStringLiteral("Журнал"));
        QTRY_COMPARE(w->size(), plain + QSize(0, 16));
        QCOMPARE(expression()->text(), QStringLiteral("((2 + 3) + 4) * 2 ="));

        click(QStringLiteral("hex 0 not bin"));
        auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
        QCOMPARE(number->text().size(), 64);
        QVERIFY(number->fontMetrics().horizontalAdvance(number->text()) <= number->contentsRect().width());
        QVERIFY(expression()->fontMetrics().horizontalAdvance(expression()->text()) <= expression()->contentsRect().width());
    }

    QPushButton *bit(int n) const { return qobject_cast<QPushButton *>(w->control(IDC_BIT_FIRST + n)); }
    // a real click: whatever is on top at this place gets it
    void clickBit(int n)
    {
        const QPoint place = bit(n)->mapTo(w, bit(n)->rect().center());
        QWidget *top = w->childAt(place);
        QCOMPARE(top, static_cast<QWidget *>(bit(n)));
        QTest::mouseClick(top, Qt::LeftButton, {}, top->mapFrom(w, place));
    }

    // the cells are below the number, the rest moves down; every cell can be hit and flips its bit
    void bitPanel()
    {
        for (int theme : { Light, Dark, Classic }) for (int l = 0; l < 3; l++) {
            open(l, "ru", theme);
            const QSize plain = w->size();
            const QRect digit = w->control(IDC_BUTTON_7)->geometry(), field = w->control(IDC_TEXT_OUTPUT)->geometry();
            QVERIFY(!bit(0));                                   // the classic look by default
            QTest::keyClicks(w, QStringLiteral("7019,22"));
            QTest::keyClick(w, Qt::Key_B, Qt::ControlModifier);
            QCoreApplication::processEvents();
            const int panel = l == LAYOUT_STANDARD ? 76 : 40;
            QTRY_COMPARE(w->size(), plain + QSize(0, panel));
            QCOMPARE(w->control(IDC_BUTTON_7)->geometry(), digit.translated(0, panel));
            QCOMPARE(w->control(IDC_TEXT_OUTPUT)->geometry(), field);
            QCOMPARE(lcd(), QStringLiteral("7019,22"));
            for (int n = 0; n < 64; n++) {
                QVERIFY(bit(n) && bit(n)->isVisible() && bit(n)->isEnabled());
                QCOMPARE(bit(n)->isChecked(), bool(7019ULL >> n & 1));
                QCOMPARE(bit(n)->text(), QString::number(bit(n)->isChecked()));
                QCOMPARE(bit(n)->toolTip(), QStringLiteral("Бит %1 = %2").arg(n).arg(1ULL << n));
                QCOMPARE(bit(n)->accessibleName(), bit(n)->toolTip());
            }
            clickBit(0);
            QCOMPARE(lcd(), QStringLiteral("7018,"));
            QTest::keyClick(w, Qt::Key_Escape);
            for (int n = 0; n < 64; n++) {
                clickBit(n);
                QCOMPARE(lcd(), QString::number(1ULL << n) + QLatin1Char(','));
                for (int other = 0; other < 64; other++) QCOMPARE(bit(other)->isChecked(), other == n);
                clickBit(n);
                QCOMPARE(lcd(), QStringLiteral("0,"));
            }
            QTest::mouseDClick(bit(5), Qt::LeftButton);         // two clicks
            QCOMPARE(lcd(), QStringLiteral("0,"));

            clickBit(3);                                        // the keys still go to the calculator
            QVERIFY(!bit(3)->hasFocus());
            QTest::keyClicks(w->focusWidget() ? w->focusWidget() : w, QStringLiteral("+2"));
            QTest::keyClick(w, Qt::Key_Return);
            QCOMPARE(lcd(), QStringLiteral("10,"));
            QVERIFY(!bit(0)->isChecked() && bit(1)->isChecked() && !bit(2)->isChecked() && bit(3)->isChecked());

            // the history and the expression line fit, too
            triggerMenu(QStringLiteral("Журнал"));
            triggerMenu(QStringLiteral("Строка выражения"));
            QTRY_COMPARE(w->size(), plain + QSize(l == LAYOUT_SCIENTIFIC ? 291 : l == LAYOUT_STANDARD ? 292 : 295, 16 + panel));
            clickBit(0);
            QCOMPARE(expression()->text(), QStringLiteral("11"));
            triggerMenu(QStringLiteral("Журнал"));
            triggerMenu(QStringLiteral("Строка выражения"));

            QTest::keyClick(w, Qt::Key_B, Qt::ControlModifier);
            QCoreApplication::processEvents();
            QTRY_COMPARE(w->size(), plain);
            QVERIFY(!bit(0));
            QCOMPARE(w->control(IDC_BUTTON_7)->geometry(), digit);
            QCOMPARE(lcd(), QStringLiteral("11,"));
        }
    }

    // in Hex, Oct and Bin only the bits of the chosen size, after an error none
    void bitsThatCanBePressed()
    {
        open(LAYOUT_SCIENTIFIC);
        triggerMenu(QStringLiteral("Биты числа"));
        QVERIFY(bit(0));
        auto enabled = [this] { int count = 0; for (int n = 0; n < 64; n++) count += bit(n)->isEnabled(); return count; };
        click(QStringLiteral("hex F F"));
        QCOMPARE(enabled(), 64);
        for (int size : { 16, 8, 32 }) {
            click(QLatin1String(size == 16 ? "word" : size == 8 ? "byte" : "dword"));
            QCOMPARE(enabled(), size);
            QVERIFY(bit(size - 1)->isEnabled() && !bit(size)->isEnabled());
            QTest::mouseClick(bit(size), Qt::LeftButton);
            QCOMPARE(lcd(), QStringLiteral("FF"));
        }
        click(QStringLiteral("dec 1 / 0 ="));
        QCOMPARE(enabled(), 0);
        for (int n = 0; n < 64; n++) QVERIFY(!bit(n)->isChecked());
        click(QStringLiteral("c"));
        QCOMPARE(enabled(), 64);
    }

    // drawn four times as large, so that the thin strokes of the digits have their real colour
    static QImage large(QWidget *widget)
    {
        QImage image(widget->size() * 4, QImage::Format_RGB32);
        image.setDevicePixelRatio(4);
        image.fill(widget->palette().color(QPalette::Window));
        widget->render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
        return image;
    }
    // the colour that differs most from the background
    static QColor ink(const QImage &image, QColor back)
    {
        QColor best = back;
        for (int y = 0; y < image.height(); y++) for (int x = 0; x < image.width(); x++)
            if (contrast(image.pixelColor(x, y), back) > contrast(best, back)) best = image.pixelColor(x, y);
        return best;
    }
    void bitsAreReadable()
    {
        open(LAYOUT_SCIENTIFIC);
        triggerMenu(QStringLiteral("Биты числа"));
        QVERIFY(bit(0));
        click(QStringLiteral("hex byte 1"));
        for (int t : { Light, Dark, Classic, Light }) {
            app->command(calc32::IDM_THEME_FIRST + t);
            QCoreApplication::processEvents();
            const QColor window(colours[t].window);
            const QImage panel = bit(0)->parentWidget()->grab().toImage();
            QCOMPARE(pixel(panel, bit(0)->x(), bit(0)->geometry().center().y()), window);       // a gap between the cells
            QList<QColor> backs;
            for (int n : { 0, 1, 8 }) {                         // 1, 0 and one that cannot be pressed
                const QImage cell = large(bit(n));
                const QColor back = cell.pixelColor(10, cell.height() / 2), text = ink(cell.copy(12, 8, cell.width() - 24, cell.height() - 16), back);
                backs << back;
                if (n < 8) QVERIFY2(contrast(text, back) >= 4.5, qPrintable(QStringLiteral("%1 on %2, theme %3").arg(text.name(), back.name()).arg(t)));
                else       QVERIFY2(contrast(text, back) > 1.3 && contrast(text, back) < 4, qPrintable(QStringLiteral("%1 on %2").arg(text.name(), back.name())));
            }
            QVERIFY2(contrast(backs[0], backs[1]) >= 3, qPrintable(backs[0].name() + QLatin1Char(' ') + backs[1].name()));
            QVERIFY(contrast(backs[2], window) < contrast(backs[1], window));           // it recedes into the window
            int numbers = 0;
            for (QLabel *label : w->centralWidget()->findChildren<QLabel *>()) {
                if (label->y() < bit(63)->y() || label->y() > bit(0)->y()) continue;
                const QImage number = large(label);
                QVERIFY2(contrast(ink(number, window), window) >= 4.5, qPrintable(label->text()));
                QVERIFY(label->fontInfo().pixelSize() < bit(0)->fontInfo().pixelSize());
                numbers++;
            }
            QCOMPARE(numbers, 8);
        }
    }

    // what makes it look like the Windows calculator: the kinds of the controls, the colours of the labels, the field with the number
    void look()
    {
        for (int theme : { Light, Dark, Classic }) {
            open(LAYOUT_SCIENTIFIC, "ru", theme);
            QCoreApplication::processEvents();
            const Colours &t = colours[theme];
            QVERIFY(!(w->windowFlags() & Qt::WindowMaximizeButtonHint));
            QCOMPARE(QApplication::style()->pixelMetric(QStyle::PM_ButtonShiftHorizontal), int(theme == Classic));       // the style of Windows 95: a pressed button moves
            const QPalette now = QApplication::palette();
            QVERIFY(now.color(QPalette::Highlight) == QColor(t.highlight) && now.color(QPalette::HighlightedText) == QColor(t.highlightText));
            QVERIFY(now.color(QPalette::ToolTipBase) == QColor(t.base) && now.color(QPalette::ToolTipText) == QColor(t.text));
            QCOMPARE(now.color(QPalette::Link), QColor(t.blue));
            for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText }) {
                QCOMPARE(now.color(QPalette::Active, role), QColor(t.text));
                QCOMPARE(now.color(QPalette::Disabled, role), QColor(t.disabled));
            }
            // the circles and squares have the size that is usual in Qt, whoever draws them
            QStyleOptionButton option;
            for (int id : { IDC_RADIO_HEX, IDC_CHECK_INV }) {
                const QWidget *mark = w->control(id);
                option.initFrom(mark);
                const int usual = theme == Light ? 14 : theme == Classic && id == IDC_RADIO_HEX ? 12 : 13;
                const QRect place = mark->style()->subElementRect(id == IDC_CHECK_INV ? QStyle::SE_CheckBoxIndicator : QStyle::SE_RadioButtonIndicator, &option, mark);
                QVERIFY2(place.width() == usual && place.height() == place.width(), qPrintable(QStringLiteral("%1 %2").arg(t.key).arg(place.width())));
            }
            for (int id : { IDC_RADIO_HEX, IDC_RADIO_BIN, IDC_RADIO_DEG, IDC_RADIO_GRAD, IDC_RADIO_BYTE }) QVERIFY(qobject_cast<QRadioButton *>(w->control(id)));
            for (int id : { IDC_CHECK_INV, IDC_CHECK_HYP }) QVERIFY(qobject_cast<QCheckBox *>(w->control(id)));
            QCOMPARE(w->centralWidget()->findChildren<QRadioButton *>().size(), 11);
            QCOMPARE(w->centralWidget()->findChildren<QCheckBox *>().size(), 2);
            click(QStringLiteral("7 ms"));
            QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);      // the buttons of the statistics are enabled
            const struct { int id; unsigned colour; } labels[] = {
                { IDC_BUTTON_MC, t.red }, { IDC_BUTTON_DIV, t.red }, { IDC_BUTTON_EQU, t.red }, { IDC_BUTTON_CANC, t.red }, { IDC_BUTTON_7, t.blue }, { IDC_BUTTON_PI, t.blue },
                { IDC_BUTTON_STA, t.blue }, { IDC_BUTTON_SIN, t.purple }, { IDC_BUTTON_LEFTPAR, t.purple }, { IDC_BUTTON_NF, t.purple } };
            for (const auto &l : labels) {
                const QImage button = large(w->control(l.id));
                const QRect inside = button.rect().adjusted(16, 16, -16, -16);              // without the border
                const QColor back = button.pixelColor(inside.topLeft()), text = ink(button.copy(inside), back), want(l.colour);
                const int differs = qAbs(text.red() - want.red()) + qAbs(text.green() - want.green()) + qAbs(text.blue() - want.blue());
                QVERIFY2(differs < 60, qPrintable(QStringLiteral("%1: %2, not %3").arg(l.id).arg(text.name(), want.name())));
            }
            w->closeStatistics();

            auto *number = qobject_cast<QLabel *>(w->control(IDC_TEXT_OUTPUT));
            QCOMPARE(number->cursor().shape(), Qt::IBeamCursor);                // it can be selected
            const QImage field = number->grab().toImage();
            QCOMPARE(pixel(field, 20, 10), QColor(t.base));
            QVERIFY(pixel(field, 0, 10) != QColor(t.base) && pixel(field, 20, 0) != QColor(t.base));     // a frame, sunken
            const QPair<double, double> free = freeColumns(number);
            QVERIFY2(free.second >= 3 && free.second < 12 && free.first > 200, qPrintable(QStringLiteral("%1 %2").arg(free.first).arg(free.second)));
            auto *memory = qobject_cast<QLabel *>(w->control(IDC_TEXT_MEMORY));
            QCOMPARE(memory->text(), QStringLiteral("M"));
            const QPair<double, double> sides = freeColumns(memory);
            QVERIFY(qAbs(sides.first - sides.second) <= 2);                     // in the middle

            open(LAYOUT_CONVERSION, "ru", theme);
            for (int id : { IDC_COMBO_CATEGORY, IDC_COMBO_FROM, IDC_COMBO_TO }) QVERIFY(qobject_cast<QComboBox *>(w->control(id)));
            QCOMPARE(w->centralWidget()->findChildren<QComboBox *>().size(), 3);
        }
    }

    // Enter in the statistics window is not one of its buttons, and a click beside the controls gives the keys back to the calculator
    void focus()
    {
        open(LAYOUT_SCIENTIFIC);
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        click(QStringLiteral("1 dat 2 dat"));
        auto *list = w->statDialog()->findChild<QListWidget *>();
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(list->item(0)).center());
        QTest::keyClick(list, Qt::Key_Return);
        QTest::keyClick(w->statDialog(), Qt::Key_Return);
        QVERIFY(w->statDialog() && w->statDialog()->isVisible());
        QCOMPARE(list->count(), 2);
        QCOMPARE(lcd(), QStringLiteral("2,"));

        open(LAYOUT_CONVERSION);
        w->activateWindow();
        QTRY_VERIFY(w->isActiveWindow());
        QWidget *box = w->control(IDC_COMBO_FROM);
        box->setFocus();
        QVERIFY(box->hasFocus());
        QTest::mouseClick(w->windowHandle(), Qt::LeftButton, {}, QPoint(3, w->height() - 3));
        QTRY_VERIFY(w->hasFocus());
    }

    // a new scale needs a restart: the user is asked whether to do it now
    void scaleQuestion()
    {
        open(LAYOUT_STANDARD);
        click(QStringLiteral("42"));
        QString question;
        int answers = 0;
        auto choose = [&](const char *scale, const char *answer) {
            question.clear();
            QTimer waiting;                                     // the question appears when the menu command is executed
            connect(&waiting, &QTimer::timeout, this, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box) return;
                waiting.stop();
                question = box->text();
                answers = int(box->buttons().size());
                for (QAbstractButton *b : box->buttons())
                    if (b->text() == QString::fromUtf8(answer)) { b->click(); return; }
                box->reject();                                  // as with Esc
            });
            waiting.start(5);
            for (QAction *a : w->menuBar()->findChildren<QAction *>())
                if (a->text() == QLatin1String(scale)) { a->trigger(); break; }
            QTest::qWait(50);
        };
        for (const char *answer : { "Позже", "Esc" }) {
            choose("150%", answer);
            QVERIFY(question.contains(QString::fromUtf8("после перезапуска")));
            QCOMPARE(answers, 2);
            QVERIFY(!w->restartRequested() && w->isVisible());
            QCOMPARE(QSettings().value(QStringLiteral("scale")).toInt(), 150);
            QCOMPARE(lcd(), QStringLiteral("42,"));
        }
        choose("100%", "");
        QVERIFY(question.isEmpty());                            // the window already has this scale
        choose("200%", "Перезапустить сейчас");
        QVERIFY(w->restartRequested() && !w->isVisible());
        QCOMPARE(QSettings().value(QStringLiteral("scale")).toInt(), 200);
    }

    // the menu switches the language on the fly and keeps everything the user has entered
    void languageSwitching()
    {
        auto choose = [this](const char *title) {
            for (QAction *a : w->menuBar()->findChildren<QAction *>())
                if (a->text() == QString::fromUtf8(title)) { a->trigger(); QCoreApplication::processEvents(); return true; }
            return false;
        };
        auto menuTitle = [this] { return w->menuBar()->actions().at(1)->text().remove(QLatin1Char('&')); };
        open(LAYOUT_SCIENTIFIC);
        click(QStringLiteral("2 + 40"));
        QVERIFY(choose("English"));
        QCOMPARE(menuTitle(), QStringLiteral("View"));
        QCOMPARE(QSettings().value(QStringLiteral("language")).toString(), QStringLiteral("en"));
        QCOMPARE(lcd(), QStringLiteral("40,"));                 // the number format is a system setting
        click(QStringLiteral("="));
        QCOMPARE(lcd(), QStringLiteral("42,"));                 // the pending operation is not lost

        click(QStringLiteral("0 1/x"));
        QCOMPARE(lcd(), QStringLiteral("Error"));
        QVERIFY(choose("Русский"));
        QCOMPARE(menuTitle(), QString::fromUtf8("Вид"));
        QCOMPARE(lcd(), QString::fromUtf8("Ошибка"));
        QVERIFY(choose("English"));

        // statistics
        click(QStringLiteral("c"));
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        click(QStringLiteral("1 dat 3 dat"));
        QVERIFY(choose("Русский"));
        QVERIFY(w->statDialog());
        QCOMPARE(w->statDialog()->findChild<QListWidget *>()->count(), 2);
        click(QStringLiteral("ave"));
        QCOMPARE(lcd(), QStringLiteral("2,"));

        // unit conversion
        open(LAYOUT_CONVERSION);
        auto combo = [this](int id) { return qobject_cast<QComboBox *>(w->control(id)); };
        combo(IDC_COMBO_CATEGORY)->setCurrentIndex(combo(IDC_COMBO_CATEGORY)->findText(QString::fromUtf8("Длина")));
        combo(IDC_COMBO_FROM)->setCurrentIndex(combo(IDC_COMBO_FROM)->findText(QString::fromUtf8("миля")));
        combo(IDC_COMBO_TO)->setCurrentIndex(combo(IDC_COMBO_TO)->findText(QString::fromUtf8("километр")));
        click(QStringLiteral("2"));
        QVERIFY(choose("English"));
        QCOMPARE(combo(IDC_COMBO_CATEGORY)->currentText(), QStringLiteral("Lengths"));
        QTest::mouseClick(w->control(IDC_BUTTON_CONVERT), Qt::LeftButton);
        QCOMPARE(lcd(), QStringLiteral("3,218688"));

        QVERIFY(choose("Same as system"));
        QCOMPARE(QSettings().value(QStringLiteral("language")).toString(), QStringLiteral("system"));
    }

    // What differs between the window and the state, "" if nothing does
    QString difference(const calc32::State &state) const
    {
        for (const auto &s : state) {
            const calc32::ItemState &want = s.second;
            const QString name = QStringLiteral("id%1").arg(s.first);
            QWidget *c = w->control(s.first);
            if (!c && w->statDialog()) c = w->statDialog()->findChild<QWidget *>(name);
            if (!c) continue;                                   // a menu item
            if (c->isEnabled() != want.enabled) return name + QLatin1String(want.enabled ? " is not enabled" : " is enabled");
            if (c->isVisible() != want.visible) return name + QLatin1String(want.visible ? " is not visible" : " is visible");
            QStringList lines;
            for (const std::string &line : want.list) lines << QString::fromStdString(line);
            const QString text = QString::fromStdString(want.text);
            if (s.first == IDC_TEXT_OUTPUT && expression()) {
                const QString typed = QString::fromStdString(want.expression), seen = expression()->text();
                if (seen != typed && !(typed.endsWith(seen.mid(1)) && expression()->toolTip().contains(typed))) return QStringLiteral("the expression is ") + seen;
            }
            if (s.first == IDC_TEXT_OUTPUT && !lines.isEmpty()) {               // the stack
                if (!stack() || stack()->accessibleName() != lines.join(QStringLiteral("; ")).replace(QLatin1Char('\n'), QStringLiteral(" = "))) return QStringLiteral("the stack");
            }
            if (auto *b = qobject_cast<QAbstractButton *>(c)) {
                if (b->text().replace(QLatin1String("&&"), QLatin1String("&")) != text) return name + QStringLiteral(" says ") + b->text();
                if (b->isCheckable() && b->isChecked() != want.checked) return name + QStringLiteral(" is checked");
            } else if (auto *l = qobject_cast<QLabel *>(c)) {
                if (l->text() != text) return name + QStringLiteral(" shows ") + l->text();
                if (l->fontMetrics().horizontalAdvance(l->text()) > l->contentsRect().width()) return l->text() + QStringLiteral(" does not fit");
            } else {
                auto *box = qobject_cast<QComboBox *>(c);
                const QAbstractItemModel *model = box ? box->model() : qobject_cast<QListWidget *>(c)->model();
                QStringList shown;
                for (int i = 0; i < model->rowCount(); i++) shown << model->index(i, 0).data().toString();
                if (shown != lines) return name + QStringLiteral(" has ") + shown.join(QLatin1Char('|'));
                if (box && box->currentIndex() != want.current) return name + QStringLiteral(" has another choice");
            }
        }
        return QString();
    }
    // Any clicks, keys and menus in any order: the window shows what the calculator says, no more and no less
    void randomUser()
    {
        std::mt19937 random(1);
        auto any = [&random](int n) { return int(random() % unsigned(qMax(n, 1))); };
        for (int session = 0; session < 12; session++) {
            open(session % 4, calc32::languages()[size_t(any(int(calc32::languages().size())))].code(), any(3));
            Recorder recorder(*w);
            delete app;
            app = new calc32::App(recorder, clipboardQt, settings, qtSystem());
            app->start();
            const auto end = qScopeGuard([this] { close(); });
            auto settle = [] { for (int i = 0; i < 2; i++) QCoreApplication::processEvents(); };        // the commands of the menu are queued, and then the new contents
            QString log;
            for (int part : { int(calc32::IDM_HISTORY), int(calc32::IDM_EXPRESSION), int(calc32::IDM_BITS), int(IDC_BUTTON_STA) })
                if (any(2) && (part != IDC_BUTTON_STA || w->control(part))) { app->command(part); log += QStringLiteral(" id%1").arg(part); }
            if (w->statDialog()) for (int id : { IDC_BUTTON_1, IDC_BUTTON_DOT, IDC_BUTTON_5, IDC_BUTTON_DAT, IDC_BUTTON_2, IDC_BUTTON_DAT }) app->command(id);
            settle();
            for (int step = 0; step < 80; step++) {
                QList<QAbstractButton *> buttons;
                for (auto *b : w->findChildren<QAbstractButton *>())
                    if (b->isVisible() && b->isEnabled() && b->objectName().startsWith(QLatin1String("id"))) buttons << b;
                QList<QAction *> actions;
                for (QAction *a : w->menuBar()->findChildren<QAction *>()) if (a->isEnabled() && !a->menu() && !a->isSeparator()) actions << a;
                auto *history = qobject_cast<QListWidget *>(w->control(calc32::IDC_LIST_HISTORY));
                auto *numbers = w->statDialog() ? w->statDialog()->findChild<QListWidget *>() : nullptr;
                QVERIFY(!buttons.isEmpty() && !actions.isEmpty());
                QString what;
                switch (any(12)) {
                case 0: case 1: { const char ch = char(33 + any(94)); what = QLatin1Char(ch); QTest::keyClicks(w, what); break; }
                case 2: { const int k = QList<int>({ Qt::Key_Return, Qt::Key_Escape, Qt::Key_Backspace, Qt::Key_Delete, Qt::Key_Insert })[any(5)]; what = QStringLiteral("key%1").arg(k); QTest::keyClick(w, Qt::Key(k)); break; }
                case 3: { const int k = Qt::Key_F2 + any(11); what = QStringLiteral("F%1").arg(k - Qt::Key_F1 + 1); QTest::keyClick(w, Qt::Key(k)); break; }
                case 4: { const int k = Qt::Key_A + any(26); what = QStringLiteral("Ctrl+") + QChar(k); QTest::keyClick(w, Qt::Key(k), Qt::ControlModifier); break; }
                case 5: { QAction *a = actions[any(actions.size())]; what = a->text(); a->trigger(); break; }
                case 6:
                    for (int id : { IDC_COMBO_CATEGORY, IDC_COMBO_FROM, IDC_COMBO_TO })
                        if (auto *box = qobject_cast<QComboBox *>(w->control(id))) { box->setCurrentIndex(any(box->count())); what = QStringLiteral("combo"); }
                    break;
                case 7:
                    if (auto *list = any(2) ? history : numbers; list && list->count()) {
                        const QPoint place = list->visualItemRect(list->item(any(list->count()))).center();
                        what = QStringLiteral("list");
                        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, place);
                        if (any(2)) QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, place);
                    }
                    break;
                case 8: what = QStringLiteral("dclick"); QTest::mouseDClick(w->control(IDC_TEXT_OUTPUT), Qt::LeftButton); break;
                case 9: {
                    if (w->statDialog() && !any(8)) { what = QStringLiteral("close"); w->statDialog()->close(); break; }
                    const int id = QList<int>({ IDC_BUTTON_STA, IDC_BUTTON_DAT, IDC_BUTTON_FE })[any(3)];       // rare ones
                    if (!w->control(id) || !w->control(id)->isEnabled()) break;
                    what = QStringLiteral("id%1").arg(id);
                    QTest::mouseClick(w->control(id), Qt::LeftButton);
                    break;
                }
                default: { QAbstractButton *b = buttons[any(buttons.size())]; what = b->objectName(); QTest::mouseClick(b, Qt::LeftButton); }
                }
                settle();
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                log += QLatin1Char(' ') + what;
                const QString wrong = difference(recorder.state);
                QVERIFY2(wrong.isEmpty(), qPrintable(wrong + QStringLiteral(" after") + log));
                QCOMPARE(QString::fromStdString(recorder.state.at(IDC_TEXT_OUTPUT).text), QString::fromUtf8(core_display()));
            }
        }
        core_set_grouping(0);
    }

    // by actual pixels: labels of the dark theme are readable (WCAG AA, 4.5:1)
    void darkIsReadable()
    {
        open(LAYOUT_SCIENTIFIC, "ru", Dark);
        for (int id : { IDC_BUTTON_7, IDC_BUTTON_ADD, IDC_BUTTON_SIN, IDC_TEXT_OUTPUT, IDC_RADIO_HEX, IDC_CHECK_INV }) {
            QWidget *c = w->control(id);
            c->ensurePolished();
            const QImage img = c->grab().toImage();
            const QColor text = c->palette().color(c->foregroundRole());
            const QColor back = img.pixelColor(img.width() / 2, 4);
            QVERIFY2(contrast(text, back) >= 4.5, qPrintable(QStringLiteral("%1: %2 on %3").arg(c->objectName(), text.name(), back.name())));
        }
    }

    // window screenshots: SCREENSHOTS=directory ctest
    void screenshots()
    {
        const QString dir = qEnvironmentVariable("SCREENSHOTS");
        if (dir.isEmpty()) QSKIP("SCREENSHOTS is not set");
        for (int t : { Light, Dark, Classic })
            for (int l = 0; l <= LAYOUT_RPN; l++) {
                open(l, "ru", t);
                if (l != LAYOUT_CONVERSION) click(QStringLiteral("1234.5"));
                if (l == LAYOUT_SCIENTIFIC) click(QStringLiteral("inv"));
                QTest::qWait(150);
                w->grab().save(QStringLiteral("%1/%2-%3.png").arg(dir, themes()[t].key).arg(l));
            }
    }
};
QTEST_MAIN(TestUi)
#include "test_ui.moc"
