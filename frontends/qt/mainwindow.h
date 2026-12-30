// The calculator window drawn with Qt. What the buttons do is decided in shared/app, this only shows it.
// License: GNU LGPL 2.1 or later.
#pragma once
#include "window.h"
#include <QHash>
#include <QMainWindow>
#include <QPointer>
class QDialog; class QLabel; class QMenu;

class StackLines;
class QFrame;

class MainWindow : public QMainWindow, public calc32::Window
{
    Q_OBJECT
public:
    explicit MainWindow(int percent = 100);     // percent: the scale this process was started with
    ~MainWindow() override;

    QWidget *control(int id) const { return m_controls.value(id); }
    QDialog *statDialog() const;
    bool restartRequested() const { return m_restart; }
    void restorePlace();

    void setEvents(calc32::Events *events) override { m_events = events; }
    std::vector<calc32::Theme> themes() const override;
    void setTheme(const std::string &key) override;
    void buildForm(calc32::Form form, const calc32::Page &page) override;
    void closeStatistics() override;
    void activateForm(calc32::Form form) override;
    void focusKeys() override { setFocus(); }
    void buildMenu(const std::vector<calc32::Menu> &menu) override;
    void showState(const calc32::State &state) override;
    void flashButton(int id) override;
    void showAbout(const std::string &name, const std::string &version, const std::string &text) override;
    bool ask(const std::string &title, const std::string &text, const std::string &yes, const std::string &no) override;
    void restart() override;
    std::string selectedText() const override;
    int selectedRow() const override;

protected:
    bool event(QEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QWidget *createControl(const calc32::Control &c, QWidget *parent);
    QLabel  *createDisplay(const calc32::Control &c, QWidget *parent);
    void placeBroom();
    void openStatistics(const calc32::Page &page);
    void fillMenu(QMenu *menu, const std::vector<calc32::Menu> &items, bool exclusive);
    QFrame *frameAround(QLabel *number, int above);             // with room for something above the number
    void addStack(QLabel *number, const std::vector<calc32::Menu> &menu);
    void addExpression(QLabel *number, const std::vector<calc32::Menu> &menu);
    void partOfDisplay(QWidget *w, const std::vector<calc32::Menu> &menu);        // its mouse
    void displayMenu(const std::vector<calc32::Menu> &items, const QPoint &globalPos);
    void showControl(QWidget *w, const calc32::ItemState &state);
    void setDisplay(const QString &text);
    void setExpression(const QString &text);
    void fitDisplayFont();
    void command(int id) { if (m_events) m_events->command(id); }

    calc32::Events *m_events = nullptr;
    const int m_percent;
    bool m_restart = false;
    QHash<int, QWidget *> m_controls;           // of the main window
    QHash<int, QWidget *> m_statControls;       // of the statistics window, while it is open
    QHash<int, QAction *> m_actions;
    QPointer<QDialog> m_stat;
    QPointer<QWidget> m_broom;                                  // in the menu bar
    int m_broomMargin = 0;
    StackLines *m_stack = nullptr;              // the numbers above the one on the display, in LAYOUT_RPN
    QPointer<QLabel> m_expression;              // the line above the number, if it is shown
};
