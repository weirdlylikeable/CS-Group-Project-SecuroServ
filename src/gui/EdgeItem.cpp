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

Qt::PenStyle styleFor(int protocol)
{
    switch (protocol) {
    case 6:  return Qt::SolidLine;     // TCP
    case 17: return Qt::DashLine;      // UDP
    case 1:  return Qt::DotLine;       // ICMP
    default: return Qt::DashDotLine;   // other / unknown
    }
}
}

EdgeItem::EdgeItem(int index, NodeItem* a, NodeItem* b, const Look& look)
    : m_index(index), m_a(a), m_b(b), m_look(look)
{
    setFlags(ItemIsSelectable);
    setAcceptHoverEvents(true);
    setZValue(m_look.flagged > 0 ? 1 : 0);   // red edges on top of grey ones
    setCursor(Qt::PointingHandCursor);

    QString tip = QString("%1 flow%2 over %3").arg(m_look.flows).arg(m_look.flows == 1 ? "" : "s").arg(m_look.protocols);
    if (m_look.flagged > 0)
        tip += QString("\n%1 predicted as an attack (mostly %2)").arg(m_look.flagged).arg(m_look.attackName);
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

void EdgeItem::setShowProtocol(bool show)
{
    if (m_showProtocol != show) {
        m_showProtocol = show;
        updatePosition();
        update();
    }
}

void EdgeItem::updateTag()
{
    m_tag.clear();
    const bool showProtocol = m_showProtocol || m_hover || isSelected();
    if (m_look.flagged > 0) {
        m_tag = QString("%1 %2/%3").arg(m_look.attackName).arg(m_look.flagged).arg(m_look.flows);
        if (showProtocol)
            m_tag = m_look.protocols + " · " + m_tag;
    } else if (showProtocol) {
        m_tag = m_look.protocols;
    }
}

void EdgeItem::updatePosition()
{
    prepareGeometryChange();
    m_line = QLineF(m_a->pos(), m_b->pos());
    updateTag();
    m_tagRect = QRectF();
    if (!m_tag.isEmpty()) {
        const QFontMetricsF fm(tagFont());
        const qreal w = fm.horizontalAdvance(m_tag) + 10;
        const qreal h = fm.height() + 4;
        // Grey tags sit a little towards the first endpoint so they overlap less in the middle.
        const QPointF at = m_look.flagged > 0 ? m_line.center() : m_line.pointAt(0.62);
        m_tagRect = QRectF(at.x() - w / 2, at.y() - h / 2, w, h);
    }
}

QPainterPath EdgeItem::shape() const
{
    QPainterPath line;
    line.moveTo(m_line.p1());
    line.lineTo(m_line.p2());
    QPainterPathStroker stroker;
    stroker.setWidth(std::max<qreal>(m_look.width + 8, 12));   // easier to click than the visible line
    QPainterPath path = stroker.createStroke(line);
    if (!m_tagRect.isNull())
        path.addRect(m_tagRect);
    return path;
}

QRectF EdgeItem::boundingRect() const
{
    const qreal pad = m_look.width / 2 + 8;
    QRectF r = QRectF(m_line.p1(), m_line.p2()).normalized().adjusted(-pad, -pad, pad, pad);
    if (!m_tagRect.isNull())
        r = r.united(m_tagRect.adjusted(-2, -2, 2, 2));
    return r;
}

void EdgeItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*)
{
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setOpacity(m_dimmed ? 0.15 : 1.0);

    const bool flagged = m_look.flagged > 0;
    const bool active = isSelected() || m_hover;
    QColor colour = flagged ? QColor("#e10600") : QColor("#5a5a62");
    if (active)
        colour = flagged ? QColor("#ff3b2f") : QColor("#d7d7db");

    // Dash patterns scale with pen width; keep them readable on thick lines.
    QPen pen(colour, m_look.width + (isSelected() ? 2 : 0), styleFor(m_look.mainProtocol), Qt::RoundCap);
    if (pen.style() != Qt::SolidLine && pen.widthF() > 3)
        pen.setCapStyle(Qt::FlatCap);
    painter->setPen(pen);
    painter->drawLine(m_line);

    if (!m_tag.isEmpty()) {
        painter->setPen(QPen(flagged ? colour : QColor("#3a3a40"), 1));
        painter->setBrush(QColor("#0b0b0c"));
        painter->drawRoundedRect(m_tagRect, 4, 4);
        painter->setFont(tagFont());
        painter->setPen(flagged ? QColor("#ff6b5e") : QColor("#a3a3aa"));
        painter->drawText(m_tagRect, Qt::AlignCenter, m_tag);
    }
}

QVariant EdgeItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemSelectedHasChanged)
        updatePosition();   // show or hide the protocol label
    return QGraphicsItem::itemChange(change, value);
}

void EdgeItem::hoverEnterEvent(QGraphicsSceneHoverEvent* event)
{
    m_hover = true;
    updatePosition();
    update();
    QGraphicsItem::hoverEnterEvent(event);
}

void EdgeItem::hoverLeaveEvent(QGraphicsSceneHoverEvent* event)
{
    m_hover = false;
    updatePosition();
    update();
    QGraphicsItem::hoverLeaveEvent(event);
}
