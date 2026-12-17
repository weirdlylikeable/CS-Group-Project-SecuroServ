#pragma once
// MainWindow: puts the four areas together and keeps the loaded data.
//
//   +-----------------------------------------------------------+
//   | Dashboard (summary counters)                              |
//   +-----------------------------------+-----------------------+
//   | NetworkGraph (topology)           | DetailsPanel          |
//   +-----------------------------------+-----------------------+
//   | FlowTable (records + predictions)                         |
//   +-----------------------------------------------------------+

#include "common/FlowRecord.h"
#include "common/GraphData.h"
#include "common/ModelInfo.h"
#include "common/Prediction.h"

#include <QMainWindow>
#include <vector>

class Dashboard;
class DetailsPanel;
class FlowTable;
class NetworkGraph;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    void loadDemoData();
    void selectFirstFlaggedEdge();   // used for screenshots and demos
    void setSignedInUser(const QString& name, const QString& email);

signals:
    void signOutRequested();

private slots:
    void openCsv();
    void showNodeDetails(int nodeIndex);
    void showEdgeDetails(int edgeIndex);
    void showOverview();
    void showAbout();

private:
    void setData(std::vector<FlowRecord> flows, std::vector<Prediction> predictions,
                 GraphData graph, ModelInfo model, const QString& sourceDescription);

    Dashboard* m_dashboard;
    NetworkGraph* m_graph;
    DetailsPanel* m_details;
    FlowTable* m_table;
    class QLabel* m_userLabel;

    std::vector<FlowRecord> m_flows;
    std::vector<Prediction> m_predictions;
    GraphData m_graphData;
    ModelInfo m_model;
    bool m_demo = true;
};
