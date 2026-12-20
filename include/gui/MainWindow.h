#pragma once
// MainWindow: puts the areas together, keeps the loaded data and the shared filter.
//
//   +-----------------------------------------------------------+
//   | HeaderBar (counters for the flows shown)                  |
//   +-----------------------------------------------------------+
//   | Filter bar: active filters · Predicted attacks only · Clear |
//   +-----------------------------------------------------------+
//   | [Dashboard] [Network explorer]                            |
//   |  Dashboard: score cards, timeline, class/protocol/endpoint |
//   |             charts, confusion matrix (click to filter)    |
//   |  Network explorer:                                        |
//   |   +-----------------------------------+-----------------+ |
//   |   | NetworkGraph (protocol menu)      | DetailsPanel    | |
//   |   +-----------------------------------+-----------------+ |
//   |   | FlowTable                                           | |
//   |   +-----------------------------------------------------+ |
//   +-----------------------------------------------------------+
//
// One FlowFilter drives everything: clicking a chart, the protocol menu or the
// "Predicted attacks only" box changes it, and applyFilter() redraws all views.

#include "common/FlowFilter.h"
#include "common/FlowRecord.h"
#include "common/GraphData.h"
#include "common/ModelInfo.h"
#include "common/Prediction.h"
#include "common/TreeModel.h"

#include <QMainWindow>
#include <map>
#include <vector>

class DashboardPage;
class DetailsPanel;
class FlowTable;
class HeaderBar;
class NetworkGraph;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QTabWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    void loadDemoData();
    // Read a CIC-IDS2017 flow CSV and show the trained model's predictions for it.
    // Returns false (after telling the user why) if the file or the model can't be used.
    bool openCsvFile(const QString& path);
    void selectFirstFlaggedEdge();   // used for screenshots and demos
    void setSignedInUser(const QString& name, const QString& email);
    void setFilter(const FlowFilter& filter);
    void showDashboard();
    void showNetworkExplorer();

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
                 ModelInfo model, const QString& sourceDescription);
    void applyFilter();
    void syncFilterControls();

    // Counts for the details panel over a set of flows (shared by endpoint and connection details).
    struct Summary {
        std::map<QString, int> protocols, labels, predicted;
        double packets = 0, confidenceSum = 0, highestAttack = 0;
    };
    Summary summarise(const std::vector<std::size_t>& ids) const;

    HeaderBar* m_header;
    DashboardPage* m_dashboard;
    QTabWidget* m_tabs;
    NetworkGraph* m_graph;
    DetailsPanel* m_details;
    FlowTable* m_table;
    QLabel* m_userLabel;
    QLabel* m_graphNote;
    QLabel* m_filterText;
    QCheckBox* m_attacksOnly;
    QPushButton* m_clearFilters;
    QComboBox* m_protocolBox;
    QCheckBox* m_protocolLabels;

    std::vector<FlowRecord> m_flows;
    std::vector<Prediction> m_predictions;
    std::vector<std::size_t> m_visible;   // ids of the flows that pass m_filter
    GraphData m_graphData;                // built from the visible flows
    ModelInfo m_model;
    FlowFilter m_filter;
    bool m_demo = true;
    TreeModel m_trainedModel;   // ml/model_100_rounds.json, loaded the first time a CSV is opened
    ModelInfo m_trainedInfo;
};
