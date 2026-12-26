// The list of finished calculations: the expression in small letters, the result in large ones below it
#pragma once
#include <QListWidget>

class HistoryList : public QListWidget
{
    Q_OBJECT
public:
    explicit HistoryList(QWidget *parent = nullptr);
    void setLines(const QStringList &lines);        // "expression\nresult", the newest first
};
