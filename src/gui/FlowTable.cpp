#include "gui/FlowTable.h"
#include "gui/Charts.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
enum Column { ColId, ColTime, ColSource, ColSrcPort, ColDest, ColDstPort, ColProto,
              ColDuration, ColPackets, ColLabel, ColPrediction, ColConfidence, ColAttackProb, ColumnCount };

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

QTableWidgetItem* percentItem(double share)
{
    // "93%" would sort as text; pad so "  9%" < " 93%" < "100%"
    auto* item = new QTableWidgetItem(QString("%1%").arg(qRound(share * 100), 3));
    item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return item;
}

QTableWidgetItem* textItem(const QString& text)
{
    return new QTableWidgetItem(text);
}

// Does the model disagree with the dataset's label?
bool disagrees(const FlowRecord& f, const Prediction& p)
{
    const int labelled = attack::classIndex(f.originalLabel);
    if (labelled >= 0)
        return labelled != p.predictedClass;
    // A label the model does not know: only compare attack vs benign.
    return p.isAttack() != (f.originalLabel != "BENIGN");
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
    m_filter->addItems({"All predictions", "Predicted attacks only", "Model disagrees with label"});
    m_showAll = new QPushButton("Back to all");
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
                                        "Predicted class", "Confidence", "P(attack)"});
    m_table->horizontalHeaderItem(ColConfidence)->setToolTip("Probability the model gave the class it chose");
    m_table->horizontalHeaderItem(ColAttackProb)->setToolTip("1 − P(BENIGN): how likely any attack class is");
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
    m_baseIds.clear();
    m_baseIds.reserve(flows.size());
    for (const FlowRecord& f : flows)
        m_baseIds.push_back(f.id);
    m_baseDescription = "All flows";
    clearScope();
}

void FlowTable::setBaseIds(const std::vector<std::size_t>& flowIds, const QString& description)
{
    m_baseIds = flowIds;
    m_baseDescription = description;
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
    m_scopeLabel->setText(m_baseDescription);
    m_showAll->setVisible(false);
    rebuild();
}

void FlowTable::rebuild()
{
    if (!m_flows || !m_predictions)
        return;

    const std::vector<std::size_t>& ids = m_scoped ? m_scopeIds : m_baseIds;
    const int mode = m_filter->currentIndex();
    m_table->setSortingEnabled(false);   // must be off while filling
    m_table->setRowCount(0);

    const QColor red("#ff3b2f");
    const QColor amber("#ffb4a6");
    int shown = 0;
    for (std::size_t id : ids) {
        if (id >= m_flows->size() || id >= m_predictions->size())
            continue;
        const FlowRecord& f = (*m_flows)[id];
        const Prediction& p = (*m_predictions)[id];
        if (mode == 1 && !p.isAttack())
            continue;
        if (mode == 2 && !disagrees(f, p))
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

        auto* pred = textItem(QString::fromStdString(attack::className(p.predictedClass)));
        auto* confidence = percentItem(p.confidence());
        auto* attackProb = percentItem(p.attackProbability());
        int runnerUp = -1;
        for (int c = 0; c < attack::kClassCount; ++c)
            if (c != p.predictedClass && (runnerUp < 0 || p.probabilities[std::size_t(c)] > p.probabilities[std::size_t(runnerUp)]))
                runnerUp = c;
        pred->setToolTip(QString("%1 %2% · next most likely: %3 %4%")
                             .arg(QString::fromStdString(attack::className(p.predictedClass)))
                             .arg(qRound(p.confidence() * 100))
                             .arg(QString::fromStdString(attack::className(runnerUp)))
                             .arg(qRound(p.probabilities[std::size_t(runnerUp)] * 100)));
        if (p.isAttack()) {
            QFont bold = pred->font();
            bold.setBold(true);
            pred->setFont(bold);
            pred->setForeground(red);
            attackProb->setForeground(red);
        }
        if (p.confidence() < 0.6)
            confidence->setForeground(amber);   // the model was unsure
        if (disagrees(f, p))
            m_table->item(row, ColLabel)->setToolTip("The model's prediction differs from this label");
        m_table->setItem(row, ColPrediction, pred);
        m_table->setItem(row, ColConfidence, confidence);
        m_table->setItem(row, ColAttackProb, attackProb);
        ++shown;
    }

    m_table->setSortingEnabled(true);
    m_table->resizeColumnsToContents();
    m_countLabel->setText(QString("%1 of %2 rows").arg(shown).arg(ids.size()));
}
