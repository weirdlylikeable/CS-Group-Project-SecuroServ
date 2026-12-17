#pragma once
// NetworkGraph: the topology view. Endpoints on a ring (an ellipse that fills
// the panel), edges between them. Nodes and labels are drawn at real pixel
// size, so the ring is re-laid out when the panel changes size.
// Scroll to zoom, drag the background to pan, drag a node to move it,
// click a node or edge to select it.

#include "common/GraphData.h"

#include <QGraphicsView>
#include <vector>

class QGraphicsScene;
class NodeItem;
class EdgeItem;

class NetworkGraph : public QGraphicsView {
    Q_OBJECT
public:
    explicit NetworkGraph(QWidget* parent = nullptr);
    ~NetworkGraph() override;

    // Draws at most maxNodes endpoints (the busiest) so big captures stay quick and readable.
    static constexpr int kMaxNodes = 60;
    void setGraph(const GraphData& graph);
    int hiddenNodeCount() const { return m_hidden; }   // endpoints left out of the drawing
    void resetView();
    void selectEdge(int edgeIndex);
    bool selectNode(const QString& ipAddress);   // false if the address is not in the graph
    void setShowProtocolLabels(bool show);

signals:
    void nodeClicked(int nodeIndex);    // index into GraphData::nodes
    void edgeClicked(int edgeIndex);    // index into GraphData::edges
    void selectionCleared();

protected:
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private slots:
    void onSelectionChanged();

private:
    void layoutNodes();              // place nodes on the ring for the current panel size

    QGraphicsScene* m_scene;
    std::vector<NodeItem*> m_nodes;
    std::vector<EdgeItem*> m_edges;
    std::vector<QPointF> m_layoutPos;   // where layoutNodes() put each node
    bool m_userZoomed = false;
    bool m_userArranged = false;     // a node was dragged; keep the user's layout
    bool m_showProtocols = false;
    int m_hidden = 0;
};
