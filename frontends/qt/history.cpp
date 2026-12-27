#include "history.h"
#include <QtWidgets>

namespace {
const int MARGIN = 6, RESULT_FONT = 17, RESULT_FONT_MIN = 11, EXPRESSION_LINES = 3;      // pixels, lines

class Delegate : public QStyledItemDelegate
{
    static QString expression(const QModelIndex &i) { return i.data().toString().section(QLatin1Char('\n'), 0, 0); }

    static QStringList wrap(const QString &text, const QFont &font, int width, int maxLines,
                            QTextOption::WrapMode mode = QTextOption::WrapAtWordBoundaryOrAnywhere)
    {
        QStringList lines;
        QTextLayout layout(text, font);
        QTextOption option;
        option.setWrapMode(mode);
        layout.setTextOption(option);
        layout.beginLayout();
        for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
            line.setLineWidth(width);
            if (lines.size() == maxLines - 1) {
                lines << QFontMetrics(font).elidedText(text.mid(line.textStart()), Qt::ElideRight, width);
                break;
            }
            lines << text.mid(line.textStart(), line.textLength()).trimmed();
        }
        layout.endLayout();
        return lines;
    }
    // What to draw for one item, used for its height too
    struct Lines {
        QStringList expression, result;
        QFont small, large;
        int height() const
        {
            return 2 * MARGIN + int(expression.size()) * QFontMetrics(small).height() + int(result.size()) * QFontMetrics(large).height();
        }
    };
    static Lines lines(const QStyleOptionViewItem &option, const QModelIndex &index)
    {
        const int width = textWidth(option.widget);
        const QString text = result(index);
        Lines l;
        l.small = l.large = option.font;
        l.expression = wrap(expression(index), l.small, width, EXPRESSION_LINES);           // the rest is in the tool tip
        for (int px = RESULT_FONT; px >= RESULT_FONT_MIN; px--) {
            l.large.setPixelSize(px);
            if (QFontMetrics(l.large).horizontalAdvance(text) < width) break;             // not <=: it is rounded
        }
        l.result = wrap(text, l.large, width, 1000, QTextOption::WrapAnywhere);                                        // a number is never cut off
        return l;
    }

public:
    static QString result(const QModelIndex &i)     { return i.data().toString().section(QLatin1Char('\n'), 1, 1); }
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        return { textWidth(option.widget), lines(option, index).height() };
    }

    static int textWidth(const QWidget *list)
    {
        return static_cast<const QAbstractItemView *>(list)->viewport()->width() - 2 * MARGIN;
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const bool selected = option.state & QStyle::State_Selected;
        const int width = textWidth(option.widget);
        const Lines l = lines(option, index);
        QRect r(option.rect.right() - MARGIN - width, option.rect.top() + MARGIN, width, 0);
        auto draw = [&](const QStringList &text, const QFont &font) {
            p->setFont(font);
            r.setHeight(QFontMetrics(font).height());
            for (const QString &line : text) {
                p->drawText(r, Qt::AlignRight | Qt::AlignVCenter, line);
                r.translate(0, r.height());
            }
        };
        p->save();
        if (selected) p->fillRect(option.rect, option.palette.highlight());
        p->setPen(option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
        p->setOpacity(0.7);
        draw(l.expression, l.small);
        p->setOpacity(1);
        draw(l.result, l.large);
        p->restore();
    }
};
}

HistoryList::HistoryList(QWidget *parent) : QListWidget(parent)
{
    setItemDelegate(new Delegate(this));
    setFont(QApplication::font());                                  // a desktop may have another one for lists, which is not drawn
    setFocusPolicy(Qt::NoFocus);                                    // the keys belong to the calculator
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setResizeMode(QListView::Adjust);                               // the width changes when the scroll bar appears
}

QString HistoryList::selectedResult() const
{
    const QModelIndexList chosen = selectedIndexes();
    return chosen.isEmpty() ? QString() : Delegate::result(chosen.first());
}

void HistoryList::setLines(const QStringList &lines)
{
    QStringList shown;
    for (int i = 0; i < count(); i++) shown << item(i)->text();
    if (shown == lines) return;                                     // keep the selection and the position
    clear();
    addItems(lines);
    for (int i = 0; i < count(); i++) item(i)->setToolTip(QStringLiteral("<qt>%1</qt>").arg(lines[i].toHtmlEscaped()));      // <qt>: long ones are wrapped
    scrollToTop();
}

BroomButton::BroomButton(QWidget *parent) : QToolButton(parent)
{
    setAutoRaise(true);
    setCursor(Qt::ArrowCursor);
}

void BroomButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    QColor color = palette().color(QPalette::Active, QPalette::WindowText);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    if (isEnabled() && underMouse()) {
        QColor back = color;
        back.setAlphaF(isDown() ? 0.25 : 0.12);
        p.setBrush(back);
        p.drawRoundedRect(rect(), 3, 3);
    }
    if (!isEnabled()) color.setAlphaF(0.35);
    p.setBrush(color);

    const double unit = qMin(width(), height()) / 18.5;             // the turned broom is almost 16 units high and wide
    p.translate(width() / 2.0, height() / 2.0);
    p.scale(unit, unit);
    p.translate(1, -0.8);                                           // its middle
    p.rotate(40);
    p.drawRoundedRect(QRectF(-0.8, -8.5, 1.6, 7.7), 0.8, 0.8);      // handle
    p.drawRoundedRect(QRectF(-2.7, -1.2, 5.4, 2), 0.6, 0.6);        // binding
    for (int i = -1; i <= 1; i++)                                   // bristles
        p.drawPolygon(QPolygonF({ { i * 1.8 - 0.75, 1.6 }, { i * 1.8 + 0.75, 1.6 }, { i * 3.1 + 1.3, 7.5 }, { i * 3.1 - 1.3, 7.5 } }));
}
