#include "gui/Charts.h"

#include <QFontMetrics>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <algorithm>
#include <cmath>

QString shortClassName(int cls)
{
    switch (cls) {
    case 0: return "Benign";
    case 1: return "Hulk";
    case 2: return "GoldenEye";
    case 3: return "slowloris";
    case 4: return "Slowhttptest";
    case 5: return "Heartbleed";
    default: return QString::fromStdString(attack::className(cls));
    }
}

QColor classColor(int cls)
{
    switch (cls) {
    case 0: return QColor("#6b6b74");
    case 1: return QColor("#e10600");
    case 2: return QColor("#ff6b5e");
    case 3: return QColor("#ffb4a6");
    case 4: return QColor("#d0507f");
    case 5: return QColor("#f2f2f3");
    default: return QColor("#8a8a92");
    }
}

namespace {
const QColor kText("#ececec");
const QColor kMuted("#8a8a92");
const QColor kGrid("#232327");
const QColor kRed("#e10600");
const QColor kHot("#ff3b2f");

QString number(double v) { return QLocale().toString(qlonglong(std::llround(v))); }
}

// =====================================================================
// BarChart
// =====================================================================
namespace {
constexpr int kRowH = 26;
constexpr int kTopPad = 2;
}

BarChart::BarChart(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void BarChart::setBars(const QVector<Bar>& bars)
{
    m_bars = bars;
    m_hover = -1;
    updateGeometry();
    update();
}

void BarChart::setSelectedKey(int key)
{
    m_selected = key;
    update();
}

QSize BarChart::sizeHint() const { return {300, kTopPad * 2 + std::max<int>(3, int(m_bars.size())) * kRowH}; }
QSize BarChart::minimumSizeHint() const { return {220, kTopPad * 2 + std::max<int>(3, int(m_bars.size())) * kRowH}; }

int BarChart::barAt(const QPoint& pos) const
{
    const int i = (pos.y() - kTopPad) / kRowH;
    return (pos.y() >= kTopPad && i >= 0 && i < int(m_bars.size())) ? i : -1;
}

void BarChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont font = p.font();
    font.setPointSizeF(9);
    p.setFont(font);

    if (m_bars.isEmpty()) {
        p.setPen(kMuted);
        p.drawText(rect(), Qt::AlignCenter, m_emptyText);
        return;
    }

    double maxTotal = 0;
    for (const Bar& b : m_bars)
        maxTotal = std::max(maxTotal, b.total);
    if (maxTotal <= 0)
        maxTotal = 1;

    const int labelW = std::min(130, int(width() * 0.36));
    const int valueW = 56;
    const int trackX = labelW + 8;
    const int trackW = std::max(20, width() - trackX - valueW - 6);
    const bool anySelected = m_selected != kNone &&
        std::any_of(m_bars.begin(), m_bars.end(), [this](const Bar& b) { return b.key == m_selected; });

    for (int i = 0; i < int(m_bars.size()); ++i) {
        const Bar& b = m_bars[i];
        const int y = kTopPad + i * kRowH;
        const bool selected = b.key == m_selected;
        p.setOpacity(anySelected && !selected ? 0.45 : 1.0);

        if (i == m_hover || selected) {
            p.setPen(Qt::NoPen);
            p.setBrush(selected ? QColor("#22100f") : QColor("#1a1a1e"));
            p.drawRoundedRect(QRectF(0, y + 1, width(), kRowH - 2), 5, 5);
        }

        QFont f = font;
        f.setBold(selected);
        p.setFont(f);
        p.setPen(selected ? QColor("#ffffff") : kText);
        const QString label = QFontMetrics(f).elidedText(b.label, Qt::ElideRight, labelW - 8);
        p.drawText(QRect(8, y, labelW - 8, kRowH), Qt::AlignVCenter | Qt::AlignLeft, label);

        // Track, then the bar, then the red (flagged) part from the left.
        const QRectF track(trackX, y + 7, trackW, kRowH - 14);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#1b1b1f"));
        p.drawRoundedRect(track, 3, 3);
        const qreal w = std::max<qreal>(b.total > 0 ? 2 : 0, trackW * b.total / maxTotal);
        p.setBrush(b.color);
        p.drawRoundedRect(QRectF(track.left(), track.top(), w, track.height()), 3, 3);
        if (b.flagged > 0) {
            const qreal fw = std::max<qreal>(2, trackW * b.flagged / maxTotal);
            p.setBrush(kRed);
            p.drawRoundedRect(QRectF(track.left(), track.top(), fw, track.height()), 3, 3);
        }
        if (selected) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(kHot, 1.5));
            p.drawRoundedRect(QRectF(track.left() - 1, track.top() - 1, w + 2, track.height() + 2), 3, 3);
        }

        p.setFont(font);
        p.setPen(selected ? QColor("#ffffff") : kMuted);
        p.drawText(QRect(trackX + trackW + 4, y, valueW, kRowH), Qt::AlignVCenter | Qt::AlignRight, number(b.total));
    }
}

void BarChart::mouseMoveEvent(QMouseEvent* event)
{
    const int i = barAt(event->position().toPoint());
    if (i != m_hover) {
        m_hover = i;
        setCursor(i >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        setToolTip(i >= 0 ? m_bars[i].tooltip : QString());
        update();
    }
}

void BarChart::mousePressEvent(QMouseEvent* event)
{
    const int i = barAt(event->position().toPoint());
    if (i >= 0 && event->button() == Qt::LeftButton)
        emit barClicked(m_bars[i].key);
}

void BarChart::leaveEvent(QEvent*)
{
    m_hover = -1;
    update();
}

// =====================================================================
// TimelineChart
// =====================================================================
TimelineChart::TimelineChart(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void TimelineChart::setBuckets(const QVector<Bucket>& buckets, int bucketMinutes)
{
    m_buckets = buckets;
    m_bucketMinutes = std::max(1, bucketMinutes);
    m_hover = -1;
    update();
}

void TimelineChart::setSelection(int fromMinute, int toMinute)
{
    m_selFrom = fromMinute;
    m_selTo = toMinute;
    update();
}

QRectF TimelineChart::plotRect() const
{
    return QRectF(46, 10, width() - 46 - 8, height() - 10 - 26);
}

int TimelineChart::bucketAt(qreal x) const
{
    const QRectF r = plotRect();
    if (m_buckets.isEmpty() || r.width() <= 0)
        return -1;
    const int i = int((x - r.left()) / (r.width() / m_buckets.size()));
    return std::clamp(i, 0, int(m_buckets.size()) - 1);
}

void TimelineChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont font = p.font();
    font.setPointSizeF(8.5);
    p.setFont(font);

    const QRectF r = plotRect();
    if (m_buckets.isEmpty()) {
        p.setPen(kMuted);
        p.drawText(rect(), Qt::AlignCenter, "No flows with a readable time");
        return;
    }

    int maxCount = 1;
    for (const Bucket& b : m_buckets)
        maxCount = std::max(maxCount, b.benign + b.flagged);

    // Grid and y labels (0, half, max)
    p.setPen(QPen(kGrid, 1));
    for (int k = 0; k <= 2; ++k) {
        const qreal y = r.bottom() - r.height() * k / 2.0;
        p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
    }
    p.setPen(kMuted);
    for (int k = 0; k <= 2; ++k) {
        const qreal y = r.bottom() - r.height() * k / 2.0;
        p.drawText(QRectF(0, y - 8, r.left() - 8, 16), Qt::AlignRight | Qt::AlignVCenter, number(maxCount * k / 2.0));
    }

    // Which buckets are selected (or being dragged over)?
    int selLo = -1, selHi = -1;
    if (m_dragStart >= 0) {
        selLo = std::min(m_dragStart, m_dragEnd);
        selHi = std::max(m_dragStart, m_dragEnd);
    } else if (m_selFrom >= 0 && m_selTo > m_selFrom) {
        for (int i = 0; i < int(m_buckets.size()); ++i) {
            const int s = m_buckets[i].startMinute;
            if (s + m_bucketMinutes > m_selFrom && s < m_selTo) {
                if (selLo < 0) selLo = i;
                selHi = i;
            }
        }
    }
    const bool hasSel = selLo >= 0;

    const qreal colW = r.width() / m_buckets.size();
    const qreal gap = colW > 6 ? 1.5 : 0.5;
    for (int i = 0; i < int(m_buckets.size()); ++i) {
        const Bucket& b = m_buckets[i];
        const bool in = !hasSel || (i >= selLo && i <= selHi);
        p.setOpacity(in ? 1.0 : 0.3);
        const qreal x = r.left() + i * colW + gap / 2;
        const qreal hRed = r.height() * b.flagged / maxCount;
        const qreal hGrey = r.height() * b.benign / maxCount;
        p.setPen(Qt::NoPen);
        p.setBrush(kRed);
        p.drawRect(QRectF(x, r.bottom() - hRed, colW - gap, hRed));
        p.setBrush(i == m_hover ? QColor("#8a8a92") : QColor("#4a4a52"));
        p.drawRect(QRectF(x, r.bottom() - hRed - hGrey, colW - gap, hGrey));
    }
    p.setOpacity(1.0);

    if (hasSel) {
        const QRectF sel(r.left() + selLo * colW, r.top() - 4, (selHi - selLo + 1) * colW, r.height() + 4);
        p.setPen(QPen(kHot, 1.2, Qt::DashLine));
        p.setBrush(QColor(225, 6, 0, 22));
        p.drawRect(sel);
    }

    // x labels: each whole hour
    p.setPen(kMuted);
    for (int i = 0; i < int(m_buckets.size()); ++i) {
        const int s = m_buckets[i].startMinute;
        if (s % 60 != 0)
            continue;
        const qreal x = r.left() + i * colW;
        p.drawLine(QPointF(x, r.bottom()), QPointF(x, r.bottom() + 4));
        p.drawText(QRectF(x - 24, r.bottom() + 5, 48, 16), Qt::AlignCenter,
                   QString("%1:00").arg(s / 60, 2, 10, QChar('0')));
    }
}

void TimelineChart::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_buckets.isEmpty())
        return;
    m_dragStart = m_dragEnd = bucketAt(event->position().x());
    update();
}

void TimelineChart::mouseMoveEvent(QMouseEvent* event)
{
    if (m_buckets.isEmpty())
        return;
    const int i = bucketAt(event->position().x());
    if (m_dragStart >= 0) {
        m_dragEnd = i;
        update();
        return;
    }
    if (i != m_hover) {
        m_hover = i;
        const Bucket& b = m_buckets[i];
        const auto clock = [](int m) { return QString("%1:%2").arg(m / 60, 2, 10, QChar('0')).arg(m % 60, 2, 10, QChar('0')); };
        setToolTip(QString("%1–%2\n%3 flows · %4 predicted attack\nClick or drag to filter by time")
                       .arg(clock(b.startMinute), clock(b.startMinute + m_bucketMinutes))
                       .arg(b.benign + b.flagged).arg(b.flagged));
        update();
    }
}

void TimelineChart::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_dragStart < 0)
        return;
    const int lo = std::min(m_dragStart, m_dragEnd);
    const int hi = std::max(m_dragStart, m_dragEnd);
    m_dragStart = m_dragEnd = -1;
    const int from = m_buckets[lo].startMinute;
    const int to = m_buckets[hi].startMinute + m_bucketMinutes;
    if (from == m_selFrom && to == m_selTo)
        emit selectionCleared();          // clicking the selected window again clears it
    else
        emit rangeSelected(from, to);
    update();
}

void TimelineChart::mouseDoubleClickEvent(QMouseEvent*)
{
    m_dragStart = m_dragEnd = -1;
    emit selectionCleared();
}

void TimelineChart::leaveEvent(QEvent*)
{
    m_hover = -1;
    update();
}

// =====================================================================
// ConfusionMatrixView
// =====================================================================
namespace {
constexpr int kLeft = 116, kTop = 34, kRight = 64, kBottom = 26;
}

ConfusionMatrixView::ConfusionMatrixView(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void ConfusionMatrixView::setMatrix(const Matrix& cells)
{
    m_cells = cells;
    update();
}

void ConfusionMatrixView::setSelectedCell(int actual, int predicted)
{
    m_selRow = actual;
    m_selCol = predicted;
    update();
}

QRectF ConfusionMatrixView::cellRect(int row, int col) const
{
    const qreal cw = (width() - kLeft - kRight) / qreal(attack::kClassCount);
    const qreal ch = (height() - kTop - kBottom) / qreal(attack::kClassCount);
    return QRectF(kLeft + col * cw, kTop + row * ch, cw, ch);
}

bool ConfusionMatrixView::cellAt(const QPoint& pos, int& row, int& col) const
{
    const qreal cw = (width() - kLeft - kRight) / qreal(attack::kClassCount);
    const qreal ch = (height() - kTop - kBottom) / qreal(attack::kClassCount);
    if (pos.x() < kLeft || pos.y() < kTop || cw <= 0 || ch <= 0)
        return false;
    col = int((pos.x() - kLeft) / cw);
    row = int((pos.y() - kTop) / ch);
    return row >= 0 && row < attack::kClassCount && col >= 0 && col < attack::kClassCount;
}

void ConfusionMatrixView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont font = p.font();
    font.setPointSizeF(8.5);
    QFont bold = font;
    bold.setBold(true);

    const int n = attack::kClassCount;
    std::array<std::size_t, attack::kClassCount> rowSum{}, colSum{};
    for (int r = 0; r < n; ++r)
        for (int c = 0; c < n; ++c) {
            rowSum[std::size_t(r)] += m_cells[std::size_t(r)][std::size_t(c)];
            colSum[std::size_t(c)] += m_cells[std::size_t(r)][std::size_t(c)];
        }

    // Axis captions
    p.setFont(font);
    p.setPen(kMuted);
    p.drawText(QRectF(0, 0, kLeft - 8, kTop / 2), Qt::AlignRight | Qt::AlignVCenter, "Predicted →");
    p.drawText(QRectF(0, kTop / 2, kLeft - 8, kTop / 2 - 2), Qt::AlignRight | Qt::AlignVCenter, "Label ↓");
    for (int c = 0; c < n; ++c) {
        const QRectF cr = cellRect(0, c);
        p.setPen(kText);
        p.drawText(QRectF(cr.left(), 0, cr.width(), kTop - 4), Qt::AlignHCenter | Qt::AlignBottom,
                   QFontMetrics(font).elidedText(shortClassName(c), Qt::ElideRight, int(cr.width()) - 2));
    }
    p.setPen(kMuted);
    p.drawText(QRectF(width() - kRight, 0, kRight, kTop - 4), Qt::AlignHCenter | Qt::AlignBottom, "Recall");

    for (int r = 0; r < n; ++r) {
        const QRectF rr = cellRect(r, 0);
        p.setPen(rowSum[std::size_t(r)] ? kText : kMuted);
        p.drawText(QRectF(0, rr.top(), kLeft - 8, rr.height()), Qt::AlignRight | Qt::AlignVCenter,
                   QString::fromStdString(attack::className(r)));

        for (int c = 0; c < n; ++c) {
            const std::size_t v = m_cells[std::size_t(r)][std::size_t(c)];
            const double share = rowSum[std::size_t(r)] ? double(v) / double(rowSum[std::size_t(r)]) : 0.0;
            const QRectF cell = cellRect(r, c).adjusted(1.5, 1.5, -1.5, -1.5);
            QColor fill("#161619");
            QColor ink = kMuted;
            if (v > 0 && r == c) {             // correct: grey to near-white
                const int g = 60 + int(160 * share);
                fill = QColor(g, g, g + 6);
                ink = share > 0.5 ? QColor("#0b0b0c") : kText;
            } else if (v > 0) {                // mistake: red, stronger with more flows
                fill = QColor(225, 6, 0, 70 + int(185 * std::min(1.0, std::sqrt(share * 2))));
                ink = QColor("#ffffff");
            }
            p.setPen(Qt::NoPen);
            p.setBrush(fill);
            p.drawRoundedRect(cell, 4, 4);
            const bool inSelectedLine = (m_selRow < 0 && c == m_selCol) || (m_selCol < 0 && r == m_selRow);
            if ((r == m_selRow && c == m_selCol) || inSelectedLine) {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(kHot, inSelectedLine ? 1.5 : 2.5));
                p.drawRoundedRect(cell.adjusted(-1, -1, 1, 1), 4, 4);
            } else if (r == m_hoverRow && c == m_hoverCol) {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(QColor("#d7d7db"), 1.2));
                p.drawRoundedRect(cell, 4, 4);
            }
            p.setFont(v ? bold : font);
            p.setPen(ink);
            p.drawText(cell, Qt::AlignCenter, v ? number(double(v)) : QStringLiteral("·"));
        }

        // Recall for this row
        const std::size_t sup = rowSum[std::size_t(r)];
        p.setFont(font);
        p.setPen(sup ? kText : kMuted);
        p.drawText(QRectF(width() - kRight, rr.top(), kRight, rr.height()), Qt::AlignCenter,
                   sup ? QString::number(100.0 * double(m_cells[std::size_t(r)][std::size_t(r)]) / double(sup), 'f', 0) + "%"
                       : QStringLiteral("–"));
    }

    // Precision row
    p.setFont(font);
    const QRectF last = cellRect(n - 1, 0);
    p.setPen(kMuted);
    p.drawText(QRectF(0, last.bottom() + 2, kLeft - 8, kBottom - 2), Qt::AlignRight | Qt::AlignVCenter, "Precision");
    for (int c = 0; c < n; ++c) {
        const QRectF cr = cellRect(n - 1, c);
        const std::size_t col = colSum[std::size_t(c)];
        p.setPen(col ? kText : kMuted);
        p.drawText(QRectF(cr.left(), cr.bottom() + 2, cr.width(), kBottom - 2), Qt::AlignCenter,
                   col ? QString::number(100.0 * double(m_cells[std::size_t(c)][std::size_t(c)]) / double(col), 'f', 0) + "%"
                       : QStringLiteral("–"));
    }
}

void ConfusionMatrixView::mouseMoveEvent(QMouseEvent* event)
{
    int r = -1, c = -1;
    if (!cellAt(event->position().toPoint(), r, c))
        r = c = -1;
    if (r == m_hoverRow && c == m_hoverCol)
        return;
    m_hoverRow = r;
    m_hoverCol = c;
    setCursor(r >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (r >= 0) {
        std::size_t sup = 0;
        for (std::size_t v : m_cells[std::size_t(r)]) sup += v;
        const std::size_t v = m_cells[std::size_t(r)][std::size_t(c)];
        setToolTip(QString("Labelled %1, predicted %2\n%3 flow%4%5\nClick to show these flows")
                       .arg(QString::fromStdString(attack::className(r)), QString::fromStdString(attack::className(c)))
                       .arg(number(double(v))).arg(v == 1 ? "" : "s")
                       .arg(sup ? QString(" (%1% of the %2 flows)").arg(100.0 * double(v) / double(sup), 0, 'f', 1)
                                      .arg(QString::fromStdString(attack::className(r)))
                                : QString()));
    } else {
        setToolTip(QString());
    }
    update();
}

void ConfusionMatrixView::mousePressEvent(QMouseEvent* event)
{
    int r = -1, c = -1;
    if (event->button() == Qt::LeftButton && cellAt(event->position().toPoint(), r, c))
        emit cellClicked(r, c);
}

void ConfusionMatrixView::leaveEvent(QEvent*)
{
    m_hoverRow = m_hoverCol = -1;
    update();
}
