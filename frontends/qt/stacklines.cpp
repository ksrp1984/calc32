#include "stacklines.h"
#include <QtGui>

static const int NAME_FONT = 12, NUMBER_FONT = 15, FONT_MIN = 6, NAME_WIDTH = 18;        // pixels

void StackLines::setLines(const QStringList &lines)
{
    if (lines == m_lines) return;
    m_lines = lines;
    setAccessibleName(QString(lines.join(QStringLiteral("; "))).replace(QLatin1Char('\n'), QStringLiteral(" = ")));
    update();
}

void StackLines::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QColor strong = palette().color(QPalette::Text), back = palette().color(QPalette::Base);
    const QColor pale((strong.red() * 7 + back.red() * 3) / 10, (strong.green() * 7 + back.green() * 3) / 10, (strong.blue() * 7 + back.blue() * 3) / 10);
    for (int i = 0; i < m_lines.size(); i++) {
        const QRect line(0, i * LINE, width(), LINE);
        const QString number = m_lines[i].section(QLatin1Char('\n'), 1);
        QFont f = font();
        f.setPixelSize(NAME_FONT);
        p.setFont(f);
        p.setPen(pale);
        p.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, m_lines[i].section(QLatin1Char('\n'), 0, 0));
        for (int px = NUMBER_FONT; px >= FONT_MIN; px--) {      // a long one gets smaller, as on the display
            f.setPixelSize(px);
            if (QFontMetrics(f).horizontalAdvance(number) < width() - NAME_WIDTH) break;
        }
        p.setFont(f);
        p.setPen(strong);
        p.drawText(line, Qt::AlignRight | Qt::AlignVCenter, number);
    }
}
