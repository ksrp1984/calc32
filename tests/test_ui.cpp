// Window tests: mouse, keyboard, menus, clipboard, layout.
#include "keys.h"
#include "app.h"
#include "layout.h"
#include "mainwindow.h"
#include "system.h"
#include "themes.h"
#include <QtTest>
#include <QtWidgets>

class TestUi : public QObject
{
    Q_OBJECT
    MainWindow *w = nullptr;
    calc32::App *app = nullptr;
    QtClipboard clipboardQt;
    QtSettings settings;
    enum { Light, Dark, Classic };                              // indices into calc32::themes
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
    void open(int layout, bool russian = true, int theme = Light)
    {
        close();
        settings.setValue("layout", std::to_string(layout));
        settings.setValue("language", russian ? "ru" : "en");
        settings.setValue("theme", calc32::themes[theme].key);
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
private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("calc32-test"));
        QStandardPaths::setTestModeEnabled(true);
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
        QTest::keyClick(w, Qt::Key_F9);        QCOMPARE(lcd(), QStringLiteral("-3,"));
        QTest::keyClick(w, Qt::Key_Enter, Qt::KeypadModifier);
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
        for (int l = 0; l < 3; l++) for (bool history : { false, true }) for (const char *language : { "English", "Русский" }) {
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
    }

    void statistics()
    {
        open(LAYOUT_SCIENTIFIC);
        QVERIFY(!w->control(IDC_BUTTON_AVE)->isEnabled());
        QTest::mouseClick(w->control(IDC_BUTTON_STA), Qt::LeftButton);
        QVERIFY(w->statDialog());
        click(QStringLiteral("1 dat 2 dat 6 dat ave"));
        QCOMPARE(lcd(), QStringLiteral("3,"));
        QCOMPARE(w->statDialog()->findChild<QListWidget *>()->count(), 3);
        w->statDialog()->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!w->statDialog());
        QVERIFY(!w->control(IDC_BUTTON_AVE)->isEnabled());
    }

    // nothing overlaps and no label is cut off
    void layoutIsClean_data()
    {
        QTest::addColumn<int>("layout"); QTest::addColumn<bool>("ru"); QTest::addColumn<int>("theme");
        for (int t = 0; t < 3; t++) for (int l = 0; l < 3; l++) for (int r = 0; r < 2; r++)
            QTest::newRow(qPrintable(QStringLiteral("%1-%2-%3").arg(QLatin1String(calc32::themes[t].key)).arg(l).arg(r ? "ru" : "en"))) << l << bool(r) << t;
    }
    void layoutIsClean()
    {
        QFETCH(int, layout); QFETCH(bool, ru); QFETCH(int, theme);
        open(layout, ru, theme);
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
    }

    // Linux usually lacks Tahoma, so Qt uses the system font; many of them are wider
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
        for (int t = 0; t < 3; t++) for (int l = 0; l < 3; l++) for (int ru = 0; ru < 2; ru++) for (int hex = 0; hex < (l ? 1 : 2); hex++) {
            open(l, ru, t);
            app->command(calc32::IDM_BITS);
            QCoreApplication::processEvents();
            QVERIFY(bit(63) && bit(63)->isVisible());
            QFont f = QApplication::font();
            f.setFamily(family);
            QApplication::setFont(f);
            if (hex) app->command(IDC_RADIO_HEX);
            for (auto *b : w->centralWidget()->findChildren<QAbstractButton *>()) {
                if (!b->isVisible()) continue;
                const int need = qobject_cast<QPushButton *>(b) ? b->fontMetrics().horizontalAdvance(b->text()) + 4 : b->sizeHint().width();
                if (need > b->width()) cut << QStringLiteral("%1 (%2 > %3)").arg(b->text()).arg(need).arg(b->width());
            }
            for (auto *lb : w->centralWidget()->findChildren<QLabel *>())
                if (lb->fontMetrics().horizontalAdvance(lb->text()) > lb->width()) cut << lb->text();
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

    // the menu switches themes on the fly, the choice is saved, the displayed number is kept
    void themeSwitching()
    {
        open(LAYOUT_SCIENTIFIC);
        click(QStringLiteral("42"));
        auto displayFont = [this] { return w->control(IDC_TEXT_OUTPUT)->fontInfo().pixelSize(); };
        const int font = displayFont();
        for (int t : { Dark, Classic, Light, Dark }) {
            const calc32::Theme &theme = calc32::themes[t];
            QAction *found = nullptr;
            for (QAction *a : w->menuBar()->findChildren<QAction *>())
                if (a->text() == QString::fromUtf8(calc32::themeTitle(t, true))) found = a;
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
            open(l, true, theme);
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
        open(LAYOUT_SCIENTIFIC, true);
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
    }

    // the result of the chosen entry is copied, with Ctrl+C and with the menu; the highlight shows what
    void copyFromHistory()
    {
        for (int l = 0; l < 3; l++) {
            open(l, true);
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
            open(LAYOUT_SCIENTIFIC, true, theme);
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
        }
    }

    // How much is left free on both sides of the text in a label
    static QPair<double, double> freeColumns(QLabel *label)
    {
        const QImage image = label->grab(label->contentsRect().adjusted(0, 0, 0, -1)).toImage();       // the border can get into the last row
        const QColor back = image.pixelColor(0, 0);
        int first = image.width(), last = -1;
        for (int x = 0; x < image.width(); x++) for (int y = 0; y < image.height(); y++)
            if (image.pixelColor(x, y) != back) { first = qMin(first, x); last = x; }
        return qMakePair(first / image.devicePixelRatio(), (image.width() - 1 - last) / image.devicePixelRatio());
    }
    // The colour in the middle of a point, at any scale
    static QColor pixel(const QImage &image, int x, int y)
    {
        return image.pixelColor(int((x + 0.5) * image.devicePixelRatio()), int((y + 0.5) * image.devicePixelRatio()));
    }
    QLabel *expression() const { return w->centralWidget()->findChild<QLabel *>(QStringLiteral("expression")); }
    void triggerMenu(const QString &start)
    {
        for (QAction *a : w->menuBar()->findChildren<QAction *>())
            if (a->text().remove(QLatin1Char('&')).startsWith(start)) { a->trigger(); QCoreApplication::processEvents(); return; }
        QFAIL(qPrintable(start));
    }

    // the window gets higher, everything below the display moves down, the number stays as large as it was
    void expressionLine()
    {
        for (int theme : { Light, Dark, Classic }) for (int l = 0; l < 3; l++) {
            open(l, true, theme);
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
            QCOMPARE(pixel(both, 20, line->parentWidget()->height() - 1), pixel(classic, 20, line->parentWidget()->height() - 17));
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
                const QColor back(calc32::themes[t].base), text = line->palette().color(line->foregroundRole());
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
        open(LAYOUT_SCIENTIFIC, true, Dark);
        const QSize plain = w->size();
        triggerMenu(QStringLiteral("Журнал"));
        QTRY_COMPARE(w->size(), plain + QSize(296, 0));
        triggerMenu(QStringLiteral("Строка выражения"));
        QTRY_COMPARE(w->size(), plain + QSize(296, 16));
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
            open(l, true, theme);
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
            QTRY_COMPARE(w->size(), plain + QSize(296, 16 + panel));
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
            const QColor window(calc32::themes[t].window);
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

    // a new scale needs a restart: the user is asked whether to do it now
    void scaleQuestion()
    {
        open(LAYOUT_STANDARD);
        click(QStringLiteral("42"));
        QString question;
        auto choose = [&](const char *scale, const char *answer) {
            question.clear();
            QTimer waiting;                                     // the question appears when the menu command is executed
            connect(&waiting, &QTimer::timeout, this, [&] {
                auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!box) return;
                waiting.stop();
                question = box->text();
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

    // by actual pixels: labels of the dark theme are readable (WCAG AA, 4.5:1)
    void darkIsReadable()
    {
        open(LAYOUT_SCIENTIFIC, true, Dark);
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
            for (int l = 0; l < 3; l++) {
                open(l, true, t);
                if (l != LAYOUT_CONVERSION) click(QStringLiteral("1234.5"));
                if (l == LAYOUT_SCIENTIFIC) click(QStringLiteral("inv"));
                QTest::qWait(150);
                w->grab().save(QStringLiteral("%1/%2-%3.png").arg(dir, QLatin1String(calc32::themes[t].key)).arg(l));
            }
    }
};
QTEST_MAIN(TestUi)
#include "test_ui.moc"
