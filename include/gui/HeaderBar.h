#pragma once
// HeaderBar: the strip across the top. Logo, data source, and four counters for the
// flows currently shown (after filters): endpoints, flow records, protocols, predicted attacks.

#include <QFrame>

class QLabel;

class HeaderBar : public QFrame {
    Q_OBJECT
public:
    explicit HeaderBar(QWidget* parent = nullptr);

    void setSource(const QString& sourceDescription);
    void setStats(int endpoints, int flows, int protocols, int predictedAttacks);

private:
    QLabel* makeCard(const QString& caption, bool alert, QLayout* into);

    QLabel* m_source;
    QLabel* m_endpoints;
    QLabel* m_flows;
    QLabel* m_protocols;
    QLabel* m_flagged;
};
