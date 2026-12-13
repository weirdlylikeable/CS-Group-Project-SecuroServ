#include "gui/EdgeItem.h"
#include "gui/NodeItem.h"

#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPathStroker>
#include <algorithm>

namespace {
QFont tagFont()
{
    QFont f;
    f.setPointSizeF(7.5);
    f.setBold(true);
    return f;
}
}

EdgeItem::EdgeItem(int index, NodeItem* a, NodeItem* b, qreal width, int flowCount, int flaggedCount)
    : m_index(index), m_a(a), m_b(b), m_width(width), m_flows(flowCount), m_flagged(flaggedCount)
{
    setFlags(ItemIsSelectable);
    setAcceptHoverEvents(true);
    setZValue(m_flagged > 0 ? 1 : 0);   // red edges on top of grey ones
    setCursor(Qt::PointingHandCursor);

    QString tip = QString("%1 flow%2").arg(m_flows).arg(m_flows == 1 ? "" : "s");
    if (m_flagged > 0) {
        m_tag = QString("%1/%2 flagged").arg(m_flagged).arg(m_flows);
        tip += QString("\n%1 classified ATTACK by the model").arg(m_flagged);
    }
    setToolTip(tip);
    updatePosition();
}

void EdgeItem::setDimmed(bool dimmed)
{
    if (m_dimmed != dimmed) {
        m_dimmed = dimmed;
        update();
    }
}

void EdgeItem::updatePosition()
{
    prepareGeometryChange();
    m_line = QLineF(m_a->pos(), m_b->pos());
    if (!m_tag.isEmpty()) {
        const QFontMetricsF fm(tagFont());
        const qreal w = fm.horizontalAdvance(m_tag) + 10;
        const qreal h = fm.height() + 4;
        const QPointF mid = m_line.center();
        m_tagRect = QRectF(mid.x() - w / 2, mid.y() - h / 2, w, h);
    }
}

QPainterPath EdgeItem::shape() const
{
    QPainterPath line;
    line.moveTo(m_line.p1());
    line.lineTo(m_line.p2());
    QPainterPathStroker stroker;
    stroker.setWidth(std::max<qreal>(m_width + 8, 12));   // easier to click than the visible line
    QPainterPath path = stroker.createStroke(line);
    if (!m_tagRect.isNull())
        path.addRect(m_tagRect);
    return path;
}

QRectF EdgeItem::boundingRect() const
{
    const qreal pad = m_width / 2 + 8;
    QRectF r = QRectF(m_line.p1(), m_line.p2()).normalized().adjusted(-pad, -pad, pad, pad);
    if (!m_tagRect.isNull())
        r = r.united(m_tagRect.adjusted(-2, -2, 2, 2));
    return r;
}

void EdgeItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(m_dimmed ? 0.15 : 1.0);

    const bool flagged = m_flagged > 0;
    const bool active = isSelected() || m_hover;
    QColor colour = flagged ? QColor("#e10600") : QColor("#5a5a62");
    if (active)
        colour = flagged ? QColor("#ff3b2f") : QColor("#d7d7db");

    painter->setPen(QPen(colour, m_width + (isSelected() ? 2 : 0), Qt::SolidLine, Qt::RoundCap));
    painter->drawLine(m_line);

    if (flagged) {
        painter->setPen(QPen(colour, 1));
        painter->setBrush(QColor("#0b0b0c"));
        painter->drawRoundedRect(m_tagRect, 4, 4);
        painter->setFont(tagFont());
        painter->setPen(QColor("#ff6b5e"));
        painter->drawText(m_tagRect, Qt::AlignCenter, m_tag);
    }
}

void EdgeItem::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hover = true;
    update();
    QGraphicsItem::hoverEnterEvent(event);
}

void EdgeItem::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hover = false;
    update();
    QGraphicsItem::hoverLeaveEvent(event);
}
