#include "gui/DashboardPage.h"
#include "gui/Charts.h"

#include "common/Metrics.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>
#include <algorithm>
#include <map>
#include <unordered_map>

namespace {
QString pct(double x, int decimals = 1) { return QString::number(x * 100.0, 'f', decimals) + "%"; }
QString num(std::size_t v) { return QLocale().toString(qulonglong(v)); }

QFrame* panel(const QString& title, const QString& hint, QWidget* body, QWidget* side = nullptr)
{
    auto* frame = new QFrame();
    frame->setObjectName("Panel");
    auto* t = new QLabel(title);
    t->setObjectName("PanelTitle");
    auto* h = new QLabel(hint);
    h->setObjectName("Muted");
    h->setWordWrap(true);
    auto* v = new QVBoxLayout(frame);
    v->setContentsMargins(14, 12, 14, 12);
    v->setSpacing(4);
    v->addWidget(t);
    v->addWidget(h);
    v->addSpacing(6);
    if (side) {
        auto* row = new QHBoxLayout();
        row->setSpacing(18);
        row->addWidget(body, 3);
        row->addWidget(side, 1);
        v->addLayout(row, 1);
    } else {
        v->addWidget(body, 1);
    }
    return frame;
}
}

DashboardPage::DashboardPage(QWidget* parent) : QWidget(parent)
{
    setObjectName("DashboardPage");

    auto* cards = new QHBoxLayout();
    cards->setSpacing(12);
    m_accuracy = makeCard("Accuracy against the labels", cards);
    m_caught = makeCard("Attacks caught", cards);
    m_falseAlarms = makeCard("False alarms", cards);
    m_confidence = makeCard("Average confidence", cards);

    m_timeline = new TimelineChart();
    m_classes = new BarChart();
    m_protocols = new BarChart();
    m_endpoints = new BarChart();
    m_endpoints->setEmptyText("No endpoints");
    m_matrix = new ConfusionMatrixView();
    m_matrixNote = new QLabel();
    m_matrixNote->setObjectName("Muted");
    m_matrixNote->setWordWrap(true);
    m_matrixNote->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    auto* trio = new QHBoxLayout();
    trio->setSpacing(12);
    trio->addWidget(panel("Predicted class", "What the model called each flow. Click a bar to show only that class.", m_classes), 1);
    trio->addWidget(panel("Protocol", "TCP, UDP, ICMP… Red part = predicted attacks. Click to filter.", m_protocols), 1);
    trio->addWidget(panel("Busiest endpoints", "Click an address to find it in the network graph.", m_endpoints), 1);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addLayout(cards);
    layout->addWidget(panel("Flows over time",
                            "Grey = predicted benign, red = predicted attack. Click a bar or drag across several "
                            "to pick a time window; double-click to clear it.", m_timeline));
    layout->addLayout(trio);
    layout->addWidget(panel("Labelled vs predicted",
                            "Rows are the dataset's labels, columns are the model's predictions. The diagonal is "
                            "correct; red cells are mistakes. Click a cell to list those flows.",
                            m_matrix, m_matrixNote));
    layout->addStretch();

    connect(m_classes, &BarChart::barClicked, this, &DashboardPage::predictedClassClicked);
    connect(m_protocols, &BarChart::barClicked, this, &DashboardPage::protocolClicked);
    connect(m_timeline, &TimelineChart::rangeSelected, this, &DashboardPage::timeRangeSelected);
    connect(m_timeline, &TimelineChart::selectionCleared, this, &DashboardPage::timeRangeCleared);
    connect(m_matrix, &ConfusionMatrixView::cellClicked, this, &DashboardPage::cellClicked);
    connect(m_endpoints, &BarChart::barClicked, this, [this](int key) {
        if (key >= 0 && key < m_endpointIps.size())
            emit endpointClicked(m_endpointIps[key]);
    });
}

DashboardPage::Card DashboardPage::makeCard(const QString& caption, QHBoxLayout* into)
{
    auto* card = new QFrame();
    card->setObjectName("KpiCard");
    auto* value = new QLabel("–");
    value->setObjectName("KpiValue");
    auto* cap = new QLabel(caption);
    cap->setObjectName("KpiCaption");
    auto* detail = new QLabel();
    detail->setObjectName("Muted");
    detail->setWordWrap(true);
    auto* v = new QVBoxLayout(card);
    v->setContentsMargins(16, 12, 16, 12);
    v->setSpacing(2);
    v->addWidget(cap);
    v->addWidget(value);
    v->addWidget(detail);
    into->addWidget(card, 1);
    return {value, detail};
}

void DashboardPage::setData(const std::vector<FlowRecord>* flows, const std::vector<Prediction>* predictions)
{
    m_flows = flows;
    m_predictions = predictions;
    m_protocolOrder.clear();
    m_bucketCount = 0;
    if (!flows)
        return;

    // Time axis for the whole data set (so it does not jump when filtering) and protocol order.
    int first = 24 * 60, last = -1;
    std::map<int, std::size_t> protoCount;
    for (const FlowRecord& f : *flows) {
        if (f.minute >= 0) { first = std::min(first, f.minute); last = std::max(last, f.minute); }
        protoCount[f.protocol]++;
    }
    for (const auto& [proto, n] : protoCount)
        m_protocolOrder.push_back(proto);
    std::sort(m_protocolOrder.begin(), m_protocolOrder.end(),
              [&](int a, int b) { return protoCount[a] > protoCount[b]; });

    if (last < 0)
        return;
    const int start = first / 60 * 60;
    const int end = (last / 60 + 1) * 60;
    m_bucketMinutes = 60;
    for (int size : {1, 2, 5, 10, 15, 30, 60})
        if ((end - start) / size <= 72) { m_bucketMinutes = size; break; }
    m_firstMinute = start;
    m_bucketCount = (end - start + m_bucketMinutes - 1) / m_bucketMinutes;
}

void DashboardPage::refresh(const FlowFilter& filter)
{
    if (!m_flows || !m_predictions)
        return;

    // ---- One pass. Each chart counts the flows that pass every part of the filter but its own.
    Confusion conf, matrix;                       // cards (full filter); matrix (all but the classes)
    double confidenceSum = 0;
    std::size_t shown = 0;
    struct Endpoint { const std::string* ip = nullptr; std::size_t flows = 0, attacks = 0; };
    std::vector<Endpoint> endpoints;                 // by endpoint number (FlowRecord::sourceNode)
    QVector<TimelineChart::Bucket> buckets(m_bucketCount);
    for (int b = 0; b < m_bucketCount; ++b)
        buckets[b].startMinute = m_firstMinute + b * m_bucketMinutes;
    std::array<std::size_t, attack::kClassCount> perClass{};
    std::map<int, std::pair<std::size_t, std::size_t>> perProto;   // protocol -> (flows, attacks)

    for (const FlowRecord& f : *m_flows) {
        if (f.id >= m_predictions->size())
            continue;
        const Prediction& p = (*m_predictions)[f.id];
        const bool time = filter.timeOk(f), pred = filter.predictedOk(p), label = filter.labelOk(f), proto = filter.protocolOk(f);

        if (pred && label && proto && f.minute >= 0) {                 // timeline: all but time
            const int b = (f.minute - m_firstMinute) / m_bucketMinutes;
            if (b >= 0 && b < m_bucketCount)
                (p.isAttack() ? buckets[b].flagged : buckets[b].benign)++;
        }
        if (time && label && proto)                                    // predicted class: all but predicted
            perClass[std::size_t(p.predictedClass)]++;
        if (time && pred && label) {                                   // protocol: all but protocol
            auto& x = perProto[f.protocol];
            x.first++;
            if (p.isAttack()) x.second++;
        }
        if (time && proto)                                             // matrix: all but the two classes
            matrix.add(f.labelClass, p.predictedClass);
        if (time && pred && label && proto) {                          // cards and endpoints: everything
            conf.add(f.labelClass, p.predictedClass);
            confidenceSum += p.confidence();
            ++shown;
            for (auto [node, ip] : {std::pair{f.sourceNode, &f.sourceIP}, std::pair{f.destinationNode, &f.destinationIP}}) {
                if (node >= endpoints.size())
                    endpoints.resize(std::size_t(node) + 1);
                Endpoint& e = endpoints[node];
                e.ip = ip;
                e.flows++;
                if (p.isAttack()) e.attacks++;
            }
        }
    }

    // ---- Score cards ---------------------------------------------------------
    std::size_t attackFlows = 0;
    for (int c = 1; c < attack::kClassCount; ++c)
        attackFlows += conf.support(c);
    m_accuracy.value->setText(conf.total ? pct(conf.accuracy()) : "–");
    m_accuracy.detail->setText(conf.total ? QString("%1 of %2 flows predicted correctly").arg(num(conf.correct()), num(conf.total))
                                          : QString("No labelled flows in view"));
    m_caught.value->setText(attackFlows ? pct(double(conf.attacksCaught()) / double(attackFlows)) : "–");
    m_caught.detail->setText(attackFlows ? QString("%1 of %2 attack flows flagged; %3 given the wrong attack type")
                                               .arg(num(conf.attacksCaught()), num(attackFlows), num(conf.wrongAttackType()))
                                         : QString("No attack flows in view"));
    m_falseAlarms.value->setText(num(conf.falseAlarms()));
    m_falseAlarms.detail->setText(conf.support(0) ? QString("%1 of %2 benign flows flagged as an attack")
                                                        .arg(pct(double(conf.falseAlarms()) / double(conf.support(0))), num(conf.support(0)))
                                                  : QString("No benign flows in view"));
    m_confidence.value->setText(shown ? pct(confidenceSum / double(shown), 0) : "–");
    m_confidence.detail->setText("Probability the model gave its chosen class");

    // ---- Timeline ------------------------------------------------------------
    m_timeline->setBuckets(buckets, m_bucketMinutes);
    m_timeline->setSelection(filter.hasTime() ? filter.fromMinute : -1, filter.hasTime() ? filter.toMinute : -1);

    // ---- Predicted class -----------------------------------------------------
    QVector<BarChart::Bar> classBars;
    for (int c = 0; c < attack::kClassCount; ++c) {
        const std::size_t n = perClass[std::size_t(c)];
        BarChart::Bar b;
        b.key = c;
        b.label = QString::fromStdString(attack::className(c));
        b.total = double(n);
        b.color = classColor(c);
        b.tooltip = QString("%1 flow%2 predicted %3\nClick to show only these").arg(num(n)).arg(n == 1 ? "" : "s").arg(b.label);
        classBars.push_back(b);
    }
    m_classes->setBars(classBars);
    m_classes->setSelectedKey(filter.predictedClass >= 0 ? filter.predictedClass : BarChart::kNone);

    // ---- Protocol ------------------------------------------------------------
    QVector<BarChart::Bar> protoBars;
    for (int proto : m_protocolOrder) {
        const auto [n, attacks] = perProto[proto];
        BarChart::Bar b;
        b.key = proto;
        b.label = QString::fromStdString(protocolName(proto));
        b.total = double(n);
        b.flagged = double(attacks);
        b.tooltip = QString("%1: %2 flows, %3 predicted attack\nClick to show only %1").arg(b.label, num(n), num(attacks));
        protoBars.push_back(b);
    }
    m_protocols->setBars(protoBars);
    m_protocols->setSelectedKey(filter.protocol != FlowFilter::kAny ? filter.protocol : BarChart::kNone);

    // ---- Busiest endpoints ---------------------------------------------------
    std::vector<std::pair<std::string, std::pair<std::size_t, std::size_t>>> top;
    for (const Endpoint& e : endpoints)
        if (e.flows > 0)
            top.push_back({*e.ip, {e.flows, e.attacks}});
    const std::size_t keep = std::min<std::size_t>(7, top.size());
    std::partial_sort(top.begin(), top.begin() + std::ptrdiff_t(keep), top.end(), [](auto& a, auto& b) {
        return a.second.first != b.second.first ? a.second.first > b.second.first : a.first < b.first;
    });
    top.resize(keep);
    m_endpointIps.clear();
    QVector<BarChart::Bar> endpointBars;
    for (const auto& [ip, counts] : top) {
        BarChart::Bar b;
        b.key = int(m_endpointIps.size());
        b.label = QString::fromStdString(ip);
        b.total = double(counts.first);
        b.flagged = double(counts.second);
        b.tooltip = QString("%1\n%2 flows, %3 predicted attack\nClick to open it in the network graph")
                        .arg(b.label, num(counts.first), num(counts.second));
        m_endpointIps << b.label;
        endpointBars.push_back(b);
    }
    m_endpoints->setBars(endpointBars);

    // ---- Confusion matrix ----------------------------------------------------
    m_matrix->setMatrix(matrix.cells);
    m_matrix->setSelectedCell(filter.actualClass >= 0 ? filter.actualClass : -1,
                              filter.predictedClass >= 0 ? filter.predictedClass : -1);

    // Biggest mistake, in words
    int worstA = -1, worstP = -1;
    std::size_t worst = 0;
    for (int a = 0; a < attack::kClassCount; ++a)
        for (int p = 0; p < attack::kClassCount; ++p)
            if (a != p && matrix.cells[std::size_t(a)][std::size_t(p)] > worst) {
                worst = matrix.cells[std::size_t(a)][std::size_t(p)];
                worstA = a;
                worstP = p;
            }
    QString note = QString("<b>Accuracy</b> %1 · <b>macro F1</b> %2<br><br>")
                       .arg(matrix.total ? pct(matrix.accuracy()) : "–")
                       .arg(matrix.total ? QString::number(matrix.macroF1(), 'f', 3) : "–");
    if (worstA >= 0)
        note += QString("Most common mistake: <b>%1</b> labelled flows predicted as <b>%2</b> (%3).<br><br>")
                    .arg(QString::fromStdString(attack::className(worstA)), QString::fromStdString(attack::className(worstP)), num(worst));
    note += "<b>Recall</b>: of the flows labelled with a class, how many the model found.<br>"
            "<b>Precision</b>: of the flows the model put in a class, how many really belong there.";
    if (matrix.unknownLabel)
        note += QString("<br><br>%1 flow%2 have labels the model was not trained on and are left out.")
                    .arg(num(matrix.unknownLabel)).arg(matrix.unknownLabel == 1 ? "" : "s");
    m_matrixNote->setText(note);
}
