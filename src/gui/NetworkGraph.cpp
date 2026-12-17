#include "gui/NetworkGraph.h"
#include "gui/EdgeItem.h"
#include "gui/NodeItem.h"
#include "gui/Charts.h"

#include "common/FlowRecord.h"

#include <QGraphicsScene>
#include <QHash>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <cmath>

NetworkGraph::NetworkGraph(QWidget* parent)
    : QGraphicsView(parent), m_scene(new QGraphicsScene(this))
{
    setScene(m_scene);
    setRenderHint(QPainter::Antialiasing);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMinimumSize(360, 300);
    connect(m_scene, &QGraphicsScene::selectionChanged, this, &NetworkGraph::onSelectionChanged);
}

NetworkGraph::~NetworkGraph()
{
    // The scene deletes its items after this view is gone; stop listening first
    // so a selected item does not call back into a half-destroyed object.
    disconnect(m_scene, nullptr, this, nullptr);
    m_nodes.clear();
    m_edges.clear();
}

void NetworkGraph::setGraph(const GraphData& graph)
{
    m_nodes.clear();           // forget old pointers first...
    m_edges.clear();
    m_scene->blockSignals(true);
    m_scene->clear();          // ...then delete the old items
    m_scene->blockSignals(false);

    // Which endpoints to draw: all of them, or the busiest kMaxNodes (kept in IP order).
    std::vector<int> shown(graph.nodes.size());
    for (std::size_t i = 0; i < shown.size(); ++i)
        shown[i] = int(i);
    if (int(shown.size()) > kMaxNodes) {
        std::partial_sort(shown.begin(), shown.begin() + kMaxNodes, shown.end(),
                          [&](int a, int b) { return graph.nodes[std::size_t(a)].flowCount > graph.nodes[std::size_t(b)].flowCount; });
        shown.resize(kMaxNodes);
        std::sort(shown.begin(), shown.end());
    }
    m_hidden = int(graph.nodes.size() - shown.size());
    const int n = int(shown.size());
    if (n == 0)
        return;

    // Ring layout: angle = 2*PI*i/N, starting at the top. Positions are set in layoutNodes().
    std::size_t maxNodeFlows = 1;
    for (int i : shown)
        maxNodeFlows = std::max(maxNodeFlows, graph.nodes[std::size_t(i)].flowCount);

    QHash<QString, NodeItem*> byIp;
    for (int k = 0; k < n; ++k) {
        const int i = shown[std::size_t(k)];
        const NodeData& node = graph.nodes[std::size_t(i)];
        const qreal angle = 2 * M_PI * k / n - M_PI / 2;
        const QPointF dir(std::cos(angle), std::sin(angle));
        const qreal r = 9 + 11 * std::sqrt(double(node.flowCount) / maxNodeFlows);

        auto* item = new NodeItem(i, QString::fromStdString(node.ipAddress), r, node.flaggedFlows > 0, dir);
        m_scene->addItem(item);
        m_nodes.push_back(item);
        byIp.insert(QString::fromStdString(node.ipAddress), item);
    }
    layoutNodes();

    std::size_t maxEdgeFlows = 1;
    for (const EdgeSummary& e : graph.edges)
        if (byIp.contains(QString::fromStdString(e.endpointA)) && byIp.contains(QString::fromStdString(e.endpointB)))
            maxEdgeFlows = std::max(maxEdgeFlows, e.flowCount);

    for (int i = 0; i < int(graph.edges.size()); ++i) {
        const EdgeSummary& e = graph.edges[i];
        NodeItem* a = byIp.value(QString::fromStdString(e.endpointA));
        NodeItem* b = byIp.value(QString::fromStdString(e.endpointB));
        if (!a || !b)
            continue;   // an endpoint that is not drawn
        EdgeItem::Look look;
        look.width = 1.5 + 6.0 * double(e.flowCount) / maxEdgeFlows;
        look.flows = int(e.flowCount);
        look.flagged = int(e.predictedAttackFlows);
        look.attackName = shortClassName(e.mainAttackClass());
        look.mainProtocol = e.mainProtocol();
        QStringList names;
        for (const auto& [proto, count] : e.protocolFlows)
            names << QString::fromStdString(protocolName(proto));
        look.protocols = names.join(" + ");
        auto* item = new EdgeItem(i, a, b, look);
        item->setShowProtocol(m_showProtocols);
        m_scene->addItem(item);
        a->addEdge(item);
        b->addEdge(item);
        m_edges.push_back(item);
    }

    resetView();
}

void NetworkGraph::layoutNodes()
{
    const int n = int(m_nodes.size());
    const QSize vp = viewport()->size();
    // Leave room for the IP labels: wide at the sides, short at top and bottom.
    const qreal rx = std::max<qreal>(120, vp.width() / 2.0 - 130);
    const qreal ry = std::max<qreal>(100, vp.height() / 2.0 - 42);

    m_layoutPos.assign(n, QPointF());
    for (int i = 0; i < n; ++i) {
        const qreal angle = 2 * M_PI * i / n - M_PI / 2;
        m_layoutPos[i] = QPointF(std::cos(angle) * rx, std::sin(angle) * ry);
        m_nodes[i]->setPos(m_layoutPos[i]);   // edges follow via NodeItem::itemChange
    }
    m_scene->setSceneRect(-rx - 400, -ry - 400, 2 * rx + 800, 2 * ry + 800);   // room to pan
}

void NetworkGraph::resetView()
{
    m_userZoomed = false;
    m_userArranged = false;
    layoutNodes();
    resetTransform();
    centerOn(0, 0);
}

void NetworkGraph::mouseReleaseEvent(QMouseEvent* event)
{
    QGraphicsView::mouseReleaseEvent(event);
    for (std::size_t i = 0; i < m_nodes.size() && i < m_layoutPos.size(); ++i)
        if (m_nodes[i]->pos() != m_layoutPos[i])
            m_userArranged = true;
}

void NetworkGraph::selectEdge(int edgeIndex)
{
    for (EdgeItem* e : m_edges) {
        if (e->index() == edgeIndex) {
            m_scene->clearSelection();
            e->setSelected(true);
            return;
        }
    }
}

bool NetworkGraph::selectNode(const QString& ipAddress)
{
    for (NodeItem* n : m_nodes) {
        if (n->ipAddress() == ipAddress) {
            m_scene->clearSelection();
            n->setSelected(true);
            return true;
        }
    }
    return false;
}

void NetworkGraph::setShowProtocolLabels(bool show)
{
    m_showProtocols = show;
    for (EdgeItem* e : m_edges)
        e->setShowProtocol(show);
}

void NetworkGraph::onSelectionChanged()
{
    const QList<QGraphicsItem*> selected = m_scene->selectedItems();
    NodeItem* node = nullptr;
    EdgeItem* edge = nullptr;
    if (!selected.isEmpty()) {
        node = dynamic_cast<NodeItem*>(selected.first());
        edge = dynamic_cast<EdgeItem*>(selected.first());
    }

    // Dim everything not connected to the selection.
    for (EdgeItem* e : m_edges)
        e->setDimmed((node && !e->touches(node)) || (edge && e != edge));
    for (NodeItem* nd : m_nodes) {
        bool keep = true;
        if (node) {
            keep = (nd == node);
            for (EdgeItem* e : m_edges)
                if (e->touches(node) && e->touches(nd))
                    keep = true;
        } else if (edge) {
            keep = edge->touches(nd);
        }
        nd->setDimmed(!keep);
    }

    if (node)
        emit nodeClicked(node->index());
    else if (edge)
        emit edgeClicked(edge->index());
    else
        emit selectionCleared();
}

void NetworkGraph::wheelEvent(QWheelEvent* event)
{
    const qreal factor = std::pow(1.15, event->angleDelta().y() / 120.0);
    const qreal current = transform().m11();
    const qreal next = std::clamp(current * factor, 0.2, 5.0);
    scale(next / current, next / current);
    m_userZoomed = true;
}

void NetworkGraph::resizeEvent(QResizeEvent* event)
{
    QGraphicsView::resizeEvent(event);
    if (!m_userZoomed && !m_userArranged)
        resetView();
}

void NetworkGraph::drawBackground(QPainter* painter, const QRectF& rect)
{
    painter->fillRect(rect, QColor("#0b0b0c"));
    // Faint dot grid
    const int step = 28;
    painter->setPen(QPen(QColor("#1e1e22"), 2));
    const int left = int(std::floor(rect.left() / step)) * step;
    const int top = int(std::floor(rect.top() / step)) * step;
    for (int x = left; x < rect.right(); x += step)
        for (int y = top; y < rect.bottom(); y += step)
            painter->drawPoint(x, y);
}
