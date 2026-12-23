// The calculator window. All logic is in core/, this is only the presentation.
// License: GNU LGPL 2.1 or later.
#pragma once
#include <QMainWindow>
#include <QHash>
#include <QPointer>
class QAbstractButton; class QComboBox; class QDialog; class QLabel; class QListWidget;
struct Item; struct Lang;

// Interface language: as in the system or chosen in the menu. Number format always follows the system.
enum class Language { System, Russian, English };
Language languageFromKey(const QString &key);   // unknown name -> System
QString  languageKey(Language language);        // name used in the settings file
bool     isRussian(Language language);

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(bool russian, QWidget *parent = nullptr);
    ~MainWindow() override;

    void setLayoutMode(int layout);
    void setLanguage(Language language);        // keeps the number, mode and open windows
    void command(int id);                       // IDC_* or IDM_*
    QWidget *control(int idc) const { return m_controls.value(idc); }
    QDialog *statDialog() const;

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QWidget *createControl(const Item &it, QWidget *parent);
    void buildPage();
    void buildMenu();
    void addThemeMenu(QMenu *menu);
    void addLanguageMenu(QMenu *menu);
    void refresh();
    void setDisplay(const QString &text);
    void copy();
    void displayMenu(const QPoint &pos);
    void fillCategories();
    void fillUnits();
    void convert();
    void openStat();
    void refreshStat();
    void statCommand(int idc);
    QString text(int ids) const;

    const Lang *m_lang;
    QHash<int, QWidget *> m_controls;
    QHash<int, QAction *> m_actions;
    int  m_menuBase = 0;                        // the number base the menu was built for
    QPointer<QDialog> m_stat;
    QListWidget *m_statList = nullptr;
    QLabel *m_statCount = nullptr;
};

void applyLocale(const QLocale &locale);        // decimal point and thousands separator
