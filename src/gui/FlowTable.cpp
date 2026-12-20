#include "gui/FlowTable.h"

#include <QAbstractTableModel>
#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>
#include <algorithm>

namespace {
enum Column { ColId, ColTime, ColSource, ColSrcPort, ColDest, ColDstPort, ColProto,
              ColDuration, ColPackets, ColLabel, ColPrediction, ColConfidence, ColAttackProb, ColumnCount };

const char* kHeaders[ColumnCount] = {"ID", "Time", "Source IP", "Src port", "Destination IP", "Dst port",
                                     "Protocol", "Duration (ms)", "Packets", "Original label",
                                     "Predicted class", "Confidence", "P(attack)"};

// Does the model disagree with the dataset's label?
bool disagrees(const FlowRecord& f, const Prediction& p)
{
    if (f.labelClass >= 0)
        return f.labelClass != p.predictedClass;
    // A label the model does not know: only compare attack vs benign.
    return p.isAttack() != (f.originalLabel != "BENIGN");
}

QString percent(double share) { return QString::number(qRound(share * 100)) + "%"; }
}

// The table's rows are just flow ids; every cell is worked out when Qt asks for it.
class FlowTableModel : public QAbstractTableModel {
public:
    using QAbstractTableModel::QAbstractTableModel;

    void setSource(const std::vector<FlowRecord>* flows, const std::vector<Prediction>* predictions)
    {
        m_flows = flows;
        m_predictions = predictions;
    }
    void setRows(std::vector<std::size_t> ids)
    {
        beginResetModel();
        m_rows = std::move(ids);
        sortRows();
        endResetModel();
    }

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(m_rows.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : ColumnCount; }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal)
            return {};
        if (role == Qt::DisplayRole)
            return kHeaders[section];
        if (role == Qt::ToolTipRole && section == ColConfidence)
            return "Probability the model gave the class it chose";
        if (role == Qt::ToolTipRole && section == ColAttackProb)
            return "1 − P(BENIGN): how likely any attack class is";
        return {};
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        const FlowRecord& f = (*m_flows)[m_rows[std::size_t(index.row())]];
        const Prediction& p = (*m_predictions)[f.id];
        const int c = index.column();
        switch (role) {
        case Qt::DisplayRole:
            switch (c) {
            case ColId: return qulonglong(f.id);
            case ColTime: return QString::fromStdString(f.timestamp);
            case ColSource: return QString::fromStdString(f.sourceIP);
            case ColSrcPort: return f.sourcePort;
            case ColDest: return QString::fromStdString(f.destinationIP);
            case ColDstPort: return f.destinationPort;
            case ColProto: return QString::fromStdString(protocolName(f.protocol));
            case ColDuration: return QString::number(f.duration / 1000.0, 'f', 1);
            case ColPackets: return qlonglong(f.totalFwdPackets + f.totalBackwardPackets);
            case ColLabel: return QString::fromStdString(f.originalLabel);
            case ColPrediction: return QString::fromStdString(attack::className(p.predictedClass));
            case ColConfidence: return percent(p.confidence());
            case ColAttackProb: return percent(p.attackProbability());
            }
            break;
        case Qt::TextAlignmentRole:
            if (c == ColId || c == ColSrcPort || c == ColDstPort || c == ColDuration || c == ColPackets ||
                c == ColConfidence || c == ColAttackProb)
                return int(Qt::AlignRight | Qt::AlignVCenter);
            break;
        case Qt::ForegroundRole:
            if (p.isAttack() && (c == ColPrediction || c == ColAttackProb))
                return QColor("#ff3b2f");
            if (c == ColConfidence && p.confidence() < 0.6)
                return QColor("#ffb4a6");   // the model was unsure
            break;
        case Qt::FontRole:
            if (p.isAttack() && c == ColPrediction) {
                QFont bold;
                bold.setBold(true);
                return bold;
            }
            break;
        case Qt::ToolTipRole:
            if (c == ColPrediction) {
                int runnerUp = p.predictedClass == 0 ? 1 : 0;
                for (int k = 0; k < attack::kClassCount; ++k)
                    if (k != p.predictedClass && p.probabilities[std::size_t(k)] > p.probabilities[std::size_t(runnerUp)])
                        runnerUp = k;
                return QString("%1 %2 · next most likely: %3 %4")
                    .arg(QString::fromStdString(attack::className(p.predictedClass)), percent(p.confidence()),
                         QString::fromStdString(attack::className(runnerUp)), percent(p.probabilities[std::size_t(runnerUp)]));
            }
            if (c == ColLabel && disagrees(f, p))
                return "The model's prediction differs from this label";
            break;
        }
        return {};
    }

    void sort(int column, Qt::SortOrder order) override
    {
        m_sortColumn = column;
        m_sortOrder = order;
        emit layoutAboutToBeChanged();
        sortRows();
        emit layoutChanged();
    }

private:
    void sortRows()
    {
        if (!m_flows)
            return;
        const auto& F = *m_flows;
        const auto& P = *m_predictions;
        auto key = [&](std::size_t id) -> double {   // numeric columns
            const FlowRecord& f = F[id];
            switch (m_sortColumn) {
            case ColSrcPort: return f.sourcePort;
            case ColDstPort: return f.destinationPort;
            case ColProto: return f.protocol;
            case ColDuration: return f.duration;
            case ColPackets: return f.totalFwdPackets + f.totalBackwardPackets;
            case ColPrediction: return P[id].predictedClass;
            case ColConfidence: return P[id].confidence();
            case ColAttackProb: return P[id].attackProbability();
            default: return double(id);              // ID, and Time (flows are loaded in time order)
            }
        };
        auto text = [&](std::size_t id) -> const std::string& {
            const FlowRecord& f = F[id];
            return m_sortColumn == ColSource ? f.sourceIP : m_sortColumn == ColDest ? f.destinationIP : f.originalLabel;
        };
        const bool byText = m_sortColumn == ColSource || m_sortColumn == ColDest || m_sortColumn == ColLabel;
        const bool asc = m_sortOrder == Qt::AscendingOrder;
        auto before = [&](std::size_t a, std::size_t b) {
            if (byText)
                return asc ? text(a) < text(b) : text(b) < text(a);
            return asc ? key(a) < key(b) : key(b) < key(a);
        };
        // Rows usually arrive already in order (by ID, the default): then there is nothing to do.
        if (std::is_sorted(m_rows.begin(), m_rows.end(), before))
            return;
        if (byText) {
            std::stable_sort(m_rows.begin(), m_rows.end(), before);
            return;
        }
        // Numbers: work out each row's key once, instead of twice per comparison.
        std::vector<std::pair<double, std::size_t>> keyed(m_rows.size());
        for (std::size_t i = 0; i < m_rows.size(); ++i)
            keyed[i] = {asc ? key(m_rows[i]) : -key(m_rows[i]), m_rows[i]};
        std::stable_sort(keyed.begin(), keyed.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        for (std::size_t i = 0; i < m_rows.size(); ++i)
            m_rows[i] = keyed[i].second;
    }

    const std::vector<FlowRecord>* m_flows = nullptr;
    const std::vector<Prediction>* m_predictions = nullptr;
    std::vector<std::size_t> m_rows;
    int m_sortColumn = ColId;
    Qt::SortOrder m_sortOrder = Qt::AscendingOrder;
};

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

    m_model = new FlowTableModel(this);
    m_view = new QTableView();
    m_view->setModel(m_model);
    m_view->verticalHeader()->setVisible(false);
    m_view->verticalHeader()->setDefaultSectionSize(26);     // fixed row height: no per-row measuring
    m_view->setAlternatingRowColors(true);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setShowGrid(false);
    m_view->setSortingEnabled(true);
    m_view->sortByColumn(ColId, Qt::AscendingOrder);
    m_view->horizontalHeader()->setStretchLastSection(true);
    m_view->horizontalHeader()->setHighlightSections(false);
    m_view->horizontalHeader()->setResizeContentsPrecision(200);   // size columns from 200 rows, not all

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);
    layout->addLayout(bar);
    layout->addWidget(m_view);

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
    m_model->setSource(&flows, &predictions);
    m_sizeColumns = true;   // new data: fit the column widths once
    std::vector<std::size_t> all(flows.size());
    for (std::size_t i = 0; i < all.size(); ++i)
        all[i] = i;
    setBaseIds(std::move(all), "All flows");
}

void FlowTable::setBaseIds(std::vector<std::size_t> flowIds, const QString& description)
{
    m_baseIds = std::move(flowIds);
    m_baseDescription = description;
    m_stale = true;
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
    if (m_scoped)
        m_stale = true;
    m_scopeIds.clear();
    m_scoped = false;
    m_scopeLabel->setText(m_baseDescription);
    m_showAll->setVisible(false);
    if (m_stale)   // nothing changed since the last rebuild: keep the rows we have
        rebuild();
}

void FlowTable::rebuild()
{
    if (!m_flows || !m_predictions)
        return;

    const std::vector<std::size_t>& ids = m_scoped ? m_scopeIds : m_baseIds;
    const int mode = m_filter->currentIndex();
    std::vector<std::size_t> rows;
    rows.reserve(ids.size());
    for (std::size_t id : ids) {
        if (id >= m_flows->size() || id >= m_predictions->size())
            continue;
        const Prediction& p = (*m_predictions)[id];
        if ((mode == 1 && !p.isAttack()) || (mode == 2 && !disagrees((*m_flows)[id], p)))
            continue;
        rows.push_back(id);
    }
    const std::size_t shown = rows.size();
    m_model->setRows(std::move(rows));
    m_stale = false;
    if (m_sizeColumns) {   // measuring the text is slow, so only when new data arrives
        m_view->resizeColumnsToContents();
        m_sizeColumns = false;
    }
    const QLocale locale;
    m_countLabel->setText(QString("%1 of %2 rows").arg(locale.toString(qulonglong(shown)), locale.toString(qulonglong(ids.size()))));
}
