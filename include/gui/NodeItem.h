#pragma once
// NodeItem: one IP endpoint drawn as a circle with its address beside it.
// A red ring means the model predicted an attack class for at least one of its flows.

#include <QGraphicsItem>
#include <QString>
#include <vector>

class EdgeItem;

class NodeItem : public QGraphicsItem {
public:
    // labelDirection points away from the centre of the layout, so labels sit outside the ring.
    NodeItem(int index, const QString& ipAddress, qreal radius, bool flagged, QPointF labelDirection);

    int index() const { return m_index; }
    QString ipAddress() const { return m_label; }
    void addEdge(EdgeItem* edge) { m_edges.push_back(edge); }
    void setDimmed(bool dimmed);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    int m_index;
    QString m_label;
    qreal m_radius;
    bool m_flagged;
    bool m_hover = false;
    bool m_dimmed = false;
    QRectF m_labelRect;              // In item coordinates
    std::vector<EdgeItem*> m_edges;  // Redrawn when the node is dragged
};
