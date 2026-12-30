// Reverse Polish notation: the numbers above the one on the display, with their names at the left edge
#pragma once
#include <QWidget>

class StackLines : public QWidget
{
public:
    using QWidget::QWidget;
    void setLines(const QStringList &lines);        // "T\n0", from the top
    static constexpr int LINE = 19;                 // the height of one, pixels

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QStringList m_lines;
};
