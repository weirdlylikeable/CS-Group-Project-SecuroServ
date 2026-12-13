#include "gui/NodeItem.h"
#include "gui/EdgeItem.h"

#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QStyleOptionGraphicsItem>

namespace {
QFont labelFont()
{
    QFont f;
    f.setPointSizeF(8.5);
    return f;
}
}

NodeItem::NodeItem(int index, const QString& ipAddress, qreal radius, bool flagged, QPointF labelDirection)
    : m_index(index), m_label(ipAddress), m_radius(radius), m_flagged(flagged)
{
    setFlags(ItemIsSelectable | ItemIsMovable | ItemSendsGeometryChanges);
    setAcceptHoverEvents(true);
    setZValue(2);
    setCursor(Qt::PointingHandCursor);
    setToolTip(flagged ? ipAddress + "\nHas flows flagged as ATTACK" : ipAddress);

    // Place the label just outside the circle, in the direction away from the layout centre.
    const QFontMetricsF fm(labelFont());
    const qreal w = fm.horizontalAdvance(m_label) + 12;
    const qreal h = fm.height() + 6;
    const qreal gap = m_radius + 8;
    const QPointF c(labelDirection.x() * (gap + w / 2), labelDirection.y() * (gap + h / 2));
    m_labelRect = QRectF(c.x() - w / 2, c.y() - h / 2, w, h);
}

void NodeItem::setDimmed(bool dimmed)
{
    if (m_dimmed != dimmed) {
        m_dimmed = dimmed;
        update();
    }
}

QRectF NodeItem::boundingRect() const
{
    const qreal r = m_radius + 8;  // room for the selection ring
    return QRectF(-r, -r, 2 * r, 2 * r).united(m_labelRect);
}

QPainterPath NodeItem::shape() const
{
    QPainterPath path;
    path.addEllipse(QPointF(0, 0), m_radius + 3, m_radius + 3);
    path.addRect(m_labelRect);
    return path;
}

void NodeItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(m_dimmed ? 0.25 : 1.0);

    const QColor red("#e10600");
    const bool selected = isSelected();

    if (selected || m_hover) {   // halo
        QColor halo = m_flagged ? red : QColor("#ffffff");
        halo.setAlpha(selected ? 90 : 50);
        painter->setPen(Qt::NoPen);
        painter->setBrush(halo);
        painter->drawEllipse(QPointF(0, 0), m_radius + 7, m_radius + 7);
    }

    painter->setBrush(m_flagged ? QColor("#3a0b09") : QColor("#18181b"));
    painter->setPen(QPen(selected ? QColor("#ffffff") : (m_flagged ? red : QColor("#8a8a92")), selected ? 3 : 2));
    painter->drawEllipse(QPointF(0, 0), m_radius, m_radius);

    // Inner dot
    painter->setPen(Qt::NoPen);
    painter->setBrush(m_flagged ? red : QColor("#ececec"));
    painter->drawEllipse(QPointF(0, 0), m_radius * 0.3, m_radius * 0.3);

    // Label pill
    painter->setBrush(QColor(11, 11, 12, 225));
    painter->setPen(QPen(selected ? QColor("#ffffff") : QColor("#2a2a2e"), 1));
    painter->drawRoundedRect(m_labelRect, 5, 5);
    painter->setFont(labelFont());
    painter->setPen(m_flagged ? QColor("#ff6b5e") : QColor("#d7d7db"));
    painter->drawText(m_labelRect, Qt::AlignCenter, m_label);
}

QVariant NodeItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged) {
        for (EdgeItem* e : m_edges)
            e->updatePosition();
    }
    return QGraphicsItem::itemChange(change, value);
}

void NodeItem::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hover = true;
    update();
    QGraphicsItem::hoverEnterEvent(event);
}

void NodeItem::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hover = false;
    update();
    QGraphicsItem::hoverLeaveEvent(event);
}
