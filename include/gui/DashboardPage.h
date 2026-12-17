#pragma once
// DashboardPage: the interactive dashboard tab.
//
//   +----------+----------+----------+----------+
//   | Accuracy | Attacks  | False    | Average  |   score cards for the flows shown
//   |          | caught   | alarms   | confid.  |
//   +----------+----------+----------+----------+
//   | Flows over time (click or drag to pick a time window) |
//   +------------------+-----------------+------------------+
//   | Predicted class  | Protocol        | Busiest endpoints|  click a bar to filter
//   +------------------+-----------------+------------------+
//   | Labelled vs predicted (confusion matrix, click a cell)|
//   +-------------------------------------------------------+
//
// The page only reports clicks; MainWindow owns the filter and calls refresh().
// Each chart is drawn with its own part of the filter left out, so the other bars stay
// visible and the selected one is highlighted ("cross-filtering").

#include "common/FlowFilter.h"
#include "common/FlowRecord.h"
#include "common/Prediction.h"

#include <QStringList>
#include <QWidget>
#include <vector>

class BarChart;
class ConfusionMatrixView;
class QLabel;
class TimelineChart;

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(QWidget* parent = nullptr);

    // The page keeps pointers; MainWindow owns the vectors and calls setData again if they change.
    void setData(const std::vector<FlowRecord>* flows, const std::vector<Prediction>* predictions);
    void refresh(const FlowFilter& filter);

signals:
    void predictedClassClicked(int cls);
    void protocolClicked(int protocol);
    void timeRangeSelected(int fromMinute, int toMinute);
    void timeRangeCleared();
    void cellClicked(int actualClass, int predictedClass);
    void endpointClicked(const QString& ip);

private:
    struct Card { QLabel* value; QLabel* detail; };
    Card makeCard(const QString& caption, class QHBoxLayout* into);
    template <typename Fn> void forEachMatch(const FlowFilter& filter, Fn fn) const;

    const std::vector<FlowRecord>* m_flows = nullptr;
    const std::vector<Prediction>* m_predictions = nullptr;
    std::vector<int> m_minutes;          // minuteOfDay for each flow, worked out once
    std::vector<int> m_protocolOrder;    // protocols in the data, most flows first
    int m_firstMinute = 0, m_bucketCount = 0, m_bucketMinutes = 10;

    Card m_accuracy{}, m_caught{}, m_falseAlarms{}, m_confidence{};
    TimelineChart* m_timeline;
    BarChart* m_classes;
    BarChart* m_protocols;
    BarChart* m_endpoints;
    ConfusionMatrixView* m_matrix;
    QLabel* m_matrixNote;
    QStringList m_endpointIps;           // ips behind the endpoint bars (key = index)
};
