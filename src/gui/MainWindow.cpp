#include "gui/MainWindow.h"
#include "gui/Dashboard.h"
#include "gui/DemoData.h"
#include "gui/DetailsPanel.h"
#include "gui/FlowTable.h"
#include "gui/NetworkGraph.h"

#include <QAction>
#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStatusBar>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <set>

namespace {
QString pct(double x) { return QString::number(x * 100.0, 'f', 1) + "%"; }

// "DoS Hulk (30)\nBENIGN (2)" — one per line, most common first, at most 4 lines
QString countSummary(const std::map<QString, int>& counts)
{
    std::vector<std::pair<QString, int>> v(counts.begin(), counts.end());
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second > b.second; });
    QStringList parts;
    for (std::size_t i = 0; i < v.size() && i < 4; ++i)
        parts << QString("%1 (%2)").arg(v[i].first).arg(v[i].second);
    if (v.size() > 4)
        parts << QString("+ %1 more").arg(v.size() - 4);
    return parts.join("\n");
}

const char* kRedMeaning =
    "Red means at least one flow here got an attack score at or above the gradient-boosting "
    "model's threshold, so it was classified ATTACK. "
    "It is not confirmation that the connection or host is malicious.";
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle("SecuroServ — Network flow explorer");

    // ---- Menus ---------------------------------------------------------
    QMenu* file = menuBar()->addMenu("&File");
    QAction* openAct = file->addAction("&Open flow CSV…", this, &MainWindow::openCsv);
    openAct->setShortcut(QKeySequence::Open);
    file->addAction("Load &demo data", this, &MainWindow::loadDemoData);
    file->addSeparator();
    file->addAction("Sign &out", this, &MainWindow::signOutRequested);
    QAction* quitAct = file->addAction("&Quit", qApp, &QApplication::quit);
    quitAct->setShortcut(QKeySequence::Quit);

    QMenu* view = menuBar()->addMenu("&View");
    QMenu* help = menuBar()->addMenu("&Help");
    help->addAction("&About SecuroServ", this, &MainWindow::showAbout);

    // ---- Areas ---------------------------------------------------------
    m_dashboard = new Dashboard();
    m_graph = new NetworkGraph();
    m_details = new DetailsPanel();
    m_table = new FlowTable();

    view->addAction("&Reset graph view", m_graph, &NetworkGraph::resetView)->setShortcut(QKeySequence("Ctrl+0"));

    // Graph panel: header, view, legend
    auto* graphPanel = new QFrame();
    graphPanel->setObjectName("Panel");
    auto* graphTitle = new QLabel("Network topology");
    graphTitle->setObjectName("PanelTitle");
    auto* graphHint = new QLabel("Scroll to zoom · drag to pan · click a node or edge");
    graphHint->setObjectName("Muted");
    auto* resetBtn = new QPushButton("Reset view");
    connect(resetBtn, &QPushButton::clicked, m_graph, &NetworkGraph::resetView);
    auto* graphBar = new QHBoxLayout();
    graphBar->addWidget(graphTitle);
    graphBar->addSpacing(10);
    graphBar->addWidget(graphHint);
    graphBar->addStretch();
    graphBar->addWidget(resetBtn);

    auto* legend = new QLabel(
        "<span style='color:#e10600;font-weight:700'>━━</span>&nbsp; contains flows flagged ATTACK "
        "(not confirmed malicious) &nbsp;&nbsp;"
        "<span style='color:#5a5a62;font-weight:700'>━━</span>&nbsp; no flagged flows &nbsp;&nbsp;"
        "Line width = number of flows · Node size = flows involving the endpoint");
    legend->setObjectName("Legend");
    legend->setWordWrap(true);

    auto* graphLayout = new QVBoxLayout(graphPanel);
    graphLayout->setContentsMargins(14, 12, 14, 10);
    graphLayout->setSpacing(8);
    graphLayout->addLayout(graphBar);
    graphLayout->addWidget(m_graph, 1);
    graphLayout->addWidget(legend);

    auto* top = new QSplitter(Qt::Horizontal);
    top->addWidget(graphPanel);
    top->addWidget(m_details);
    top->setStretchFactor(0, 3);
    top->setStretchFactor(1, 1);
    top->setSizes({900, 340});
    top->setChildrenCollapsible(false);

    auto* split = new QSplitter(Qt::Vertical);
    split->addWidget(top);
    split->addWidget(m_table);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    split->setSizes({560, 250});
    split->setChildrenCollapsible(false);

    auto* central = new QWidget();
    central->setObjectName("Central");
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_dashboard);
    auto* body = new QVBoxLayout();
    body->setContentsMargins(12, 12, 12, 8);
    body->addWidget(split);
    layout->addLayout(body, 1);
    setCentralWidget(central);

    statusBar()->showMessage("Educational prototype · not a production intrusion-detection system");
    m_userLabel = new QLabel();
    m_userLabel->setObjectName("Muted");
    statusBar()->addPermanentWidget(m_userLabel);

    // ---- Wiring --------------------------------------------------------
    connect(m_graph, &NetworkGraph::nodeClicked, this, &MainWindow::showNodeDetails);
    connect(m_graph, &NetworkGraph::edgeClicked, this, &MainWindow::showEdgeDetails);
    connect(m_graph, &NetworkGraph::selectionCleared, this, &MainWindow::showOverview);
    connect(m_table, &FlowTable::scopeCleared, this, [this] { m_graph->scene()->clearSelection(); });
}

void MainWindow::setSignedInUser(const QString& name, const QString& email)
{
    m_userLabel->setText(email.isEmpty() ? QString()
                                         : QString("Signed in as %1 (%2)  ").arg(name.toHtmlEscaped(), email));
}

void MainWindow::loadDemoData()
{
    auto flows = demo::makeFlows();
    auto predictions = demo::makePredictions(flows);
    auto graph = demo::buildGraph(flows, predictions);
    m_demo = true;
    setData(std::move(flows), std::move(predictions), std::move(graph), demo::makeModelInfo(),
            "Demo data · made-up flows in CIC-IDS2017 style · gradient boosting (simulated)");
}

void MainWindow::openCsv()
{
    const QString path = QFileDialog::getOpenFileName(this, "Open network-flow CSV", QString(),
                                                      "CSV files (*.csv);;All files (*)");
    if (path.isEmpty())
        return;

    // INTEGRATION POINT — when the data and ML modules are ready:
    //   auto flows = loadFlows(path.toStdString());          // CsvReader
    //   auto predictions = predictFlows(m_trainedModel, flows);   // XGBoost model in ml/ (interface to be agreed)
    //   auto graph = buildNetworkGraph(flows, predictions);   // FlowProcessor (fills flagged counts)
    //   m_demo = false;
    //   setData(std::move(flows), std::move(predictions), std::move(graph),
    //           describeModel(m_trainedModel), QFileInfo(path).fileName());
    QMessageBox::information(this, "CSV reader not connected yet",
        QString("Selected: %1\n\nThe CSV reader (src/data/CsvReader.cpp) is not connected to the "
                "interface yet, so the demo data stays on screen.\n\nSee MainWindow::openCsv() for "
                "where to call loadFlows(), predictFlows() and buildNetworkGraph().")
            .arg(QFileInfo(path).fileName()));
}

void MainWindow::setData(std::vector<FlowRecord> flows, std::vector<Prediction> predictions,
                         GraphData graph, ModelInfo model, const QString& sourceDescription)
{
    m_flows = std::move(flows);
    m_predictions = std::move(predictions);
    m_graphData = std::move(graph);
    m_model = std::move(model);

    std::set<int> protocols;
    int flagged = 0;
    for (const FlowRecord& f : m_flows)
        protocols.insert(f.protocol);
    for (const Prediction& p : m_predictions)
        if (p.predictedAttack)
            ++flagged;

    m_dashboard->setSource(sourceDescription);
    m_dashboard->setStats(int(m_graphData.nodes.size()), int(m_flows.size()), int(protocols.size()), flagged);
    m_graph->setGraph(m_graphData);
    m_table->setFlows(m_flows, m_predictions);
    showOverview();
}

void MainWindow::showOverview()
{
    m_table->clearScope();

    // Confusion matrix of predictions against the dataset's own labels.
    int tp = 0, fp = 0, fn = 0, tn = 0;
    for (const FlowRecord& f : m_flows) {
        if (f.id >= m_predictions.size())
            continue;
        const bool actual = f.originalLabel != "BENIGN";
        const bool predicted = m_predictions[f.id].predictedAttack;
        if (actual && predicted) ++tp;
        else if (!actual && predicted) ++fp;
        else if (actual && !predicted) ++fn;
        else ++tn;
    }
    const double precision = (tp + fp) ? double(tp) / (tp + fp) : 0.0;
    const double recall = (tp + fn) ? double(tp) / (tp + fn) : 0.0;
    const double f1 = (precision + recall) > 0 ? 2 * precision * recall / (precision + recall) : 0.0;
    QStringList top;
    for (std::size_t i = 0; i < m_model.featureImportance.size() && i < 3; ++i)
        top << QString("%1 (%2)").arg(QString::fromStdString(m_model.featureImportance[i].first),
                                      QString::number(m_model.featureImportance[i].second * 100, 'f', 0) + "%");

    DetailsPanel::Rows rows = {
        {"Classifier", QString::fromStdString(m_model.name)},
        {"Trees", QString("%1, depth %2").arg(m_model.treeCount).arg(m_model.maxDepth)},
        {"Learning rate", QString::number(m_model.learningRate, 'g', 3)},
        {"Threshold", QString("Score ≥ %1 is ATTACK").arg(m_model.threshold, 0, 'f', 2)},
        {"Precision", pct(precision)},
        {"Recall", pct(recall)},
        {"F1 score", QString::number(f1, 'f', 3)},
        {"Attacks caught", QString::number(tp)},
        {"False alarms", QString::number(fp)},
        {"Missed attacks", QString::number(fn)},
        {"Correctly benign", QString::number(tn)},
        {"Top features", top.isEmpty() ? "–" : top.join("\n")},
    };
    const QString note = m_demo
        ? "Demo numbers are simulated, not measured. Replace them with ModelEvaluator results "
          "from the held-out test set. Click a node or edge to inspect it."
        : "Scores compare predictions with the CSV's labels. Click a node or edge to inspect it.";
    m_details->setDetails("Model overview", "Nothing selected",
                          QString("%1 flows classified").arg(m_flows.size()), rows, note, false);
}

void MainWindow::showNodeDetails(int nodeIndex)
{
    if (nodeIndex < 0 || nodeIndex >= int(m_graphData.nodes.size()))
        return;
    const NodeData& node = m_graphData.nodes[nodeIndex];
    const std::string& ip = node.ipAddress;

    std::vector<std::size_t> ids;
    int connections = 0, asSource = 0, asDest = 0;
    double highest = 0;
    std::map<QString, int> protocols, dstPorts, labels;
    for (const EdgeSummary& e : m_graphData.edges) {
        if (e.endpointA != ip && e.endpointB != ip)
            continue;
        ++connections;
        for (std::size_t id : e.flowIds) {
            ids.push_back(id);
            highest = std::max(highest, m_predictions[id].attackScore);
            const FlowRecord& f = m_flows[id];
            protocols[QString::fromStdString(protocolName(f.protocol))]++;
            labels[QString::fromStdString(f.originalLabel)]++;
            if (f.sourceIP == ip) ++asSource;
            else { ++asDest; dstPorts[QString::number(f.destinationPort)]++; }
        }
    }
    std::sort(ids.begin(), ids.end());

    DetailsPanel::Rows rows = {
        {"Flows involving", QString::number(node.flowCount)},
        {"Flagged ATTACK", QString("%1 of %2").arg(node.flaggedFlows).arg(node.flowCount)},
        {"Highest score", QString::number(highest, 'f', 2)},
        {"Connected to", QString("%1 endpoint%2").arg(connections).arg(connections == 1 ? "" : "s")},
        {"As source / dest.", QString("%1 / %2").arg(asSource).arg(asDest)},
        {"Protocols", countSummary(protocols)},
        {"Ports received on", dstPorts.empty() ? "–" : countSummary(dstPorts)},
        {"Dataset labels", countSummary(labels)},
    };
    const bool flagged = node.flaggedFlows > 0;
    m_details->setDetails("Selected endpoint", QString::fromStdString(ip),
                          "An IP address in the data, not necessarily one physical device.",
                          rows, flagged ? kRedMeaning : QString(), flagged);
    m_table->setScope(QString("Flows involving %1").arg(QString::fromStdString(ip)), ids);
}

void MainWindow::showEdgeDetails(int edgeIndex)
{
    if (edgeIndex < 0 || edgeIndex >= int(m_graphData.edges.size()))
        return;
    const EdgeSummary& e = m_graphData.edges[edgeIndex];

    std::map<QString, int> protocols, ports, labels;
    double highest = 0, total = 0;
    double packets = 0;
    for (std::size_t id : e.flowIds) {
        const FlowRecord& f = m_flows[id];
        protocols[QString::fromStdString(protocolName(f.protocol))]++;
        ports[QString::number(f.destinationPort)]++;
        labels[QString::fromStdString(f.originalLabel)]++;
        packets += f.totalFwdPackets + f.totalBackwardPackets;
        highest = std::max(highest, m_predictions[id].attackScore);
        total += m_predictions[id].attackScore;
    }
    const double mean = e.flowIds.empty() ? 0.0 : total / double(e.flowIds.size());
    const QString a = QString::fromStdString(e.endpointA);
    const QString b = QString::fromStdString(e.endpointB);

    DetailsPanel::Rows rows = {
        {"Flows", QString::number(e.flowCount)},
        {"Flagged ATTACK", QString("%1 of %2").arg(e.predictedAttackFlows).arg(e.flowCount)},
        {"Highest score", QString::number(highest, 'f', 2)},
        {"Average score", QString::number(mean, 'f', 2)},
        {QString("%1 → %2").arg(a, b), QString::number(e.flowsAtoB)},
        {QString("%1 → %2").arg(b, a), QString::number(e.flowsBtoA)},
        {"Destination ports", countSummary(ports)},
        {"Protocols", countSummary(protocols)},
        {"Packets (total)", QLocale().toString(qlonglong(packets))},
        {"Dataset labels", countSummary(labels)},
    };
    const bool flagged = e.predictedAttackFlows > 0;
    m_details->setDetails("Selected connection", QString("%1\n↔ %2").arg(a, b),
                          "Summary of every flow between these two endpoints, both directions.",
                          rows, flagged ? kRedMeaning : QString(), flagged);
    m_table->setScope(QString("Flows between %1 and %2").arg(a, b), e.flowIds);
}

void MainWindow::selectFirstFlaggedEdge()
{
    int best = -1;
    for (int i = 0; i < int(m_graphData.edges.size()); ++i)
        if (m_graphData.edges[i].predictedAttackFlows > 0 &&
            (best < 0 || m_graphData.edges[i].flowCount > m_graphData.edges[best].flowCount))
            best = i;
    if (best >= 0)
        m_graph->selectEdge(best);
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, "About SecuroServ",
        "<b>SecuroServ</b> — network flow explorer (prototype)<br><br>"
        "Reads recorded network-flow CSV data, draws which IP endpoints talk to each other, "
        "and marks flows that a gradient-boosting model (boosted decision trees) classifies as ATTACK.<br><br>"
        "Educational prototype for a semester project. It is not a production intrusion-detection "
        "system, and a red connection is not proof that a host is compromised.<br><br>"
        "C++17 · Qt 6 Widgets · CMake");
}
