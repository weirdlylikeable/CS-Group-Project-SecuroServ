#pragma once
// FlowTable: the individual flow records with the model's predicted class and confidence.
// Shows the flows that pass the dashboard filters; can be narrowed further to the selected
// node/edge, to predicted attacks, or to flows where the model and the label disagree.
//
// Note: QTableWidget is simple to learn but slow above ~50k rows.
// For full CIC-IDS2017 files, switch to QTableView + QAbstractTableModel.

#include "common/FlowRecord.h"
#include "common/Prediction.h"

#include <QWidget>
#include <vector>

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;

class FlowTable : public QWidget {
    Q_OBJECT
public:
    explicit FlowTable(QWidget* parent = nullptr);

    void setFlows(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions);
    // Flows that pass the dashboard filters; description e.g. "All flows" or "Filtered flows".
    void setBaseIds(const std::vector<std::size_t>& flowIds, const QString& description);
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
    QTableWidget* m_table;

    const std::vector<FlowRecord>* m_flows = nullptr;
    const std::vector<Prediction>* m_predictions = nullptr;
    std::vector<std::size_t> m_baseIds;
    QString m_baseDescription = "All flows";
    std::vector<std::size_t> m_scopeIds;
    bool m_scoped = false;
};
