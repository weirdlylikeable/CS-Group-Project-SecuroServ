#pragma once
// EdgeItem: summarised communication between two endpoints.
//   width      grows with flow count
//   colour     red = the model predicted an attack class for at least one flow
//              (not proof the connection is malicious); grey otherwise
//   line style the protocol they talk over: TCP solid, UDP dashed, ICMP dotted, other dash-dot
//   tag        on red edges: main attack type and how many flows ("DoS/DDoS 58/64");
//              with protocol labels on, or while hovered or selected, also the protocol
//              ("TCP · DoS/DDoS 58/64", or just "UDP" on grey edges)

#include <QGraphicsItem>
#include <QLineF>
#include <QString>

class NodeItem;

class EdgeItem : public QGraphicsItem {
public:
    struct Look {
        qreal width = 2;
        int flows = 0;
        int flagged = 0;             // flows predicted as an attack class
        QString attackName;          // most common predicted attack, short ("DoS/DDoS")
        QString protocols;           // "TCP", or "TCP + UDP" when mixed
        int mainProtocol = 6;        // decides the line style
    };

    EdgeItem(int index, NodeItem* a, NodeItem* b, const Look& look);

    int index() const { return m_index; }
    bool touches(const NodeItem* node) const { return node == m_a || node == m_b; }
    NodeItem* nodeA() const { return m_a; }
    NodeItem* nodeB() const { return m_b; }
    void setDimmed(bool dimmed);
    void setShowProtocol(bool show);
    void updatePosition();           // Call when either node moves

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent* event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    void updateTag();

    int m_index;
    NodeItem* m_a;
    NodeItem* m_b;
    QLineF m_line;
    Look m_look;
    bool m_showProtocol = false;
    bool m_hover = false;
    bool m_dimmed = false;
    QString m_tag;
    QRectF m_tagRect;
};
