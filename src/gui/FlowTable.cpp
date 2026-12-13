#include "gui/FlowTable.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
enum Column { ColId, ColTime, ColSource, ColSrcPort, ColDest, ColDstPort, ColProto,
              ColDuration, ColPackets, ColLabel, ColPrediction, ColVotes, ColumnCount };

QTableWidgetItem* numberItem(double value, int decimals = 0)
{
    auto* item = new QTableWidgetItem();
    if (decimals == 0)
        item->setData(Qt::DisplayRole, qlonglong(value));   // sorts as a number
    else
        item->setData(Qt::DisplayRole, QString::number(value, 'f', decimals));
    item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return item;
}

QTableWidgetItem* textItem(const QString& text)
{
    return new QTableWidgetItem(text);
}
}

FlowTable::FlowTable(QWidget* parent) : QWidget(parent)
{
    setObjectName("Panel");
    setAttribute(Qt::WA_StyledBackground);

    auto* title = new QLabel("Flow records");
    title->setObjectName("PanelTitle");
    m_scopeLabel = new QLabel("All flows");
    m_scopeLabel->setObjectName("ScopeLabel");
    m_countLabel = new QLabel();
    m_countLabel->setObjectName("Muted");

    m_filter = new QComboBox();
    m_filter->setObjectName("flowFilter");
    m_filter->addItems({"All predictions", "Flagged as ATTACK only", "Model disagrees with label"});
    m_showAll = new QPushButton("Show all flows");
    m_showAll->setVisible(false);

    auto* bar = new QHBoxLayout();
    bar->addWidget(title);
    bar->addSpacing(10);
    bar->addWidget(m_scopeLabel);
    bar->addWidget(m_showAll);
    bar->addStretch();
    bar->addWidget(m_countLabel);
    bar->addSpacing(8);
    bar->addWidget(m_filter);

    m_table = new QTableWidget(0, ColumnCount);
    m_table->setHorizontalHeaderLabels({"ID", "Time", "Source IP", "Src port", "Destination IP", "Dst port",
                                        "Protocol", "Duration (ms)", "Packets", "Original label",
                                        "Prediction", "KNN votes"});
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setShowGrid(false);
    m_table->setSortingEnabled(true);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setHighlightSections(false);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);
    layout->addLayout(bar);
    layout->addWidget(m_table);

    connect(m_filter, &QComboBox::currentIndexChanged, this, [this] { rebuild(); });
    connect(m_showAll, &QPushButton::clicked, this, [this] {
        clearScope();
        emit scopeCleared();
    });
}

void FlowTable::setFlows(const std::vector<FlowRecord>& flows, const std::vector<Prediction>& predictions)
{
    m_flows = &flows;
    m_predictions = &predictions;
    clearScope();
}

void FlowTable::setScope(const QString& description, const std::vector<std::size_t>& flowIds)
{
    m_scopeIds = flowIds;
    m_scoped = true;
    m_scopeLabel->setText(description);
    m_showAll->setVisible(true);
    rebuild();
}

void FlowTable::clearScope()
{
    m_scopeIds.clear();
    m_scoped = false;
    m_scopeLabel->setText("All flows");
    m_showAll->setVisible(false);
    rebuild();
}

void FlowTable::rebuild()
{
    if (!m_flows || !m_predictions)
        return;

    // Which flows are in scope?
    std::vector<std::size_t> ids;
    if (m_scoped) {
        ids = m_scopeIds;
    } else {
        ids.reserve(m_flows->size());
        for (const FlowRecord& f : *m_flows)
            ids.push_back(f.id);
    }

    const int mode = m_filter->currentIndex();
    m_table->setSortingEnabled(false);   // must be off while filling
    m_table->setRowCount(0);

    const QColor red("#ff3b2f");
    int shown = 0;
    for (std::size_t id : ids) {
        if (id >= m_flows->size() || id >= m_predictions->size())
            continue;
        const FlowRecord& f = (*m_flows)[id];
        const Prediction& p = (*m_predictions)[id];
        const bool labelledAttack = f.originalLabel != "BENIGN";
        if (mode == 1 && !p.predictedAttack)
            continue;
        if (mode == 2 && p.predictedAttack == labelledAttack)
            continue;

        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, ColId, numberItem(double(f.id)));
        m_table->setItem(row, ColTime, textItem(QString::fromStdString(f.timestamp)));
        m_table->setItem(row, ColSource, textItem(QString::fromStdString(f.sourceIP)));
        m_table->setItem(row, ColSrcPort, numberItem(f.sourcePort));
        m_table->setItem(row, ColDest, textItem(QString::fromStdString(f.destinationIP)));
        m_table->setItem(row, ColDstPort, numberItem(f.destinationPort));
        m_table->setItem(row, ColProto, textItem(QString::fromStdString(protocolName(f.protocol))));
        m_table->setItem(row, ColDuration, numberItem(f.duration / 1000.0, 1));
        m_table->setItem(row, ColPackets, numberItem(f.totalFwdPackets + f.totalBackwardPackets));
        m_table->setItem(row, ColLabel, textItem(QString::fromStdString(f.originalLabel)));

        auto* pred = textItem(p.predictedAttack ? "ATTACK" : "BENIGN");
        auto* votes = textItem(QString("%1 of %2").arg(p.attackVotes).arg(p.neighbourCount));
        if (p.predictedAttack) {
            QFont bold = pred->font();
            bold.setBold(true);
            pred->setFont(bold);
            pred->setForeground(red);
            votes->setForeground(red);
        }
        m_table->setItem(row, ColPrediction, pred);
        m_table->setItem(row, ColVotes, votes);
        ++shown;
    }

    m_table->setSortingEnabled(true);
    m_table->resizeColumnsToContents();
    m_countLabel->setText(QString("%1 of %2 rows").arg(shown).arg(ids.size()));
}
