// The list of finished calculations: the expression in small letters, the result in large ones below it
#pragma once
#include <QListWidget>
#include <QToolButton>

class HistoryList : public QListWidget
{
    Q_OBJECT
public:
    explicit HistoryList(QWidget *parent = nullptr);
    QString selectedResult() const;
    void setLines(const QStringList &lines);        // "expression\nresult", the newest first
};

// The button that clears the list. The picture is drawn here: it takes the colour of the theme and is sharp at any scale
class BroomButton : public QToolButton
{
    Q_OBJECT
public:
    explicit BroomButton(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;
};
