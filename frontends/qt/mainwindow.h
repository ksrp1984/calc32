// The calculator window drawn with Qt. What the buttons do is decided in shared/app, this only shows it.
// License: GNU LGPL 2.1 or later.
#pragma once
#include "window.h"
#include <QHash>
#include <QMainWindow>
#include <QPointer>
class QDialog; class QLabel; class QMenu;

class MainWindow : public QMainWindow, public calc32::Window
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    QWidget *control(int id) const { return m_controls.value(id); }
    QDialog *statDialog() const;

    void setEvents(calc32::Events *events) override { m_events = events; }
    void setTheme(const calc32::Theme &theme) override;
    void buildForm(calc32::Form form, const calc32::Page &page) override;
    void closeStatistics() override;
    void activateForm(calc32::Form form) override;
    void focusKeys() override { setFocus(); }
    void buildMenu(const std::vector<calc32::Menu> &menu) override;
    void showState(const calc32::State &state) override;
    void flashButton(int id) override;
    void showAbout(const std::string &name, const std::string &version, const std::string &text) override;
    std::string selectedText() const override;
    int selectedRow() const override;

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QWidget *createControl(const calc32::Control &c, QWidget *parent);
    QLabel  *createDisplay(const calc32::Control &c, QWidget *parent);
    void openStatistics(const calc32::Page &page);
    void fillMenu(QMenu *menu, const std::vector<calc32::Menu> &items, bool exclusive);
    void displayMenu(const std::vector<calc32::Menu> &items, const QPoint &pos);
    void showControl(QWidget *w, const calc32::ItemState &state);
    void setDisplay(const QString &text);
    void command(int id) { if (m_events) m_events->command(id); }

    calc32::Events *m_events = nullptr;
    QHash<int, QWidget *> m_controls;           // of the main window
    QHash<int, QWidget *> m_statControls;       // of the statistics window, while it is open
    QHash<int, QAction *> m_actions;
    QPointer<QDialog> m_stat;
};
