#pragma once
// Dashboard: the header strip. Logo, data source, and the four summary
// counters from the brief: endpoints, flow records, protocols, flagged flows.

#include <QFrame>

class QLabel;

class Dashboard : public QFrame {
    Q_OBJECT
public:
    explicit Dashboard(QWidget* parent = nullptr);

    void setSource(const QString& sourceDescription);
    void setStats(int endpoints, int flows, int protocols, int flaggedFlows);

private:
    QLabel* makeCard(const QString& caption, bool alert, QLayout* into);

    QLabel* m_source;
    QLabel* m_endpoints;
    QLabel* m_flows;
    QLabel* m_protocols;
    QLabel* m_flagged;
};
