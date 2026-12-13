#pragma once
// EdgeItem: summarised communication between two endpoints.
// Width grows with flow count. Red = contains one or more flows the model
// classified as ATTACK (not proof the connection is malicious).

#include <QGraphicsItem>
#include <QLineF>
#include <QString>

class NodeItem;

class EdgeItem : public QGraphicsItem {
public:
    EdgeItem(int index, NodeItem* a, NodeItem* b, qreal width, int flowCount, int flaggedCount);

    int index() const { return m_index; }
    bool touches(const NodeItem* node) const { return node == m_a || node == m_b; }
    NodeItem* nodeA() const { return m_a; }
    NodeItem* nodeB() const { return m_b; }
    void setDimmed(bool dimmed);
    void updatePosition();           // Call when either node moves

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    int m_index;
    NodeItem* m_a;
    NodeItem* m_b;
    QLineF m_line;
    qreal m_width;
    int m_flows;
    int m_flagged;
    bool m_hover = false;
    bool m_dimmed = false;
    QString m_tag;                   // "3/30 flagged", shown on red edges
    QRectF m_tagRect;
};
