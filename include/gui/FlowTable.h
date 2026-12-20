#pragma once
// FlowTable: the individual flow records with the model's predicted class and confidence.
// Shows the flows that pass the dashboard filters; can be narrowed further to the selected
// node/edge, to predicted attacks, or to flows where the model and the label disagree.
//
// Built on QTableView with a small model (FlowTableModel in FlowTable.cpp) that only keeps a
// list of flow ids: Qt draws the rows on screen and nothing else, so 700,000 rows stay quick.

#include "common/FlowRecord.h"
#include "common/Prediction.h"

#include <QWidget>
#include <vector>

class FlowTableModel;
class QComboBox;
class QLabel;
class QPushButton;
class QTableView;

class FlowTable : public QWidget {
    Q_OBJECT
public:
    explicit FlowTable(QWidget* parent = nullptr);

    void setFlows(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions);
    // Flows that pass the dashboard filters; description e.g. "All flows" or "Filtered flows".
    void setBaseIds(std::vector<std::size_t> flowIds, const QString& description);
    void setScope(const QString& description, const std::vector<std::size_t>& flowIds);
    void clearScope();

signals:
    void scopeCleared();

private:
    void rebuild();

    QLabel* m_scopeLabel;
    QLabel* m_countLabel;
    QComboBox* m_filter;
    QPushButton* m_showAll;
    QTableView* m_view;
    FlowTableModel* m_model;

    const std::vector<FlowRecord>* m_flows = nullptr;
    const std::vector<Prediction>* m_predictions = nullptr;
    std::vector<std::size_t> m_baseIds;
    QString m_baseDescription = "All flows";
    std::vector<std::size_t> m_scopeIds;
    bool m_scoped = false;
    bool m_stale = true;         // the rows must be worked out again
    bool m_sizeColumns = true;   // fit the column widths at the next rebuild
};
