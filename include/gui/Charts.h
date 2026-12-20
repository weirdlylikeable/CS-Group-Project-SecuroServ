#pragma once
// Small interactive charts for the dashboard, drawn with QPainter so the project
// needs no extra Qt module. Each one reports clicks; the owner decides what to filter.
//
//   BarChart            horizontal bars; click a bar (again to unselect)
//   TimelineChart       stacked columns over the day; click or drag to pick a time window
//   ConfusionMatrixView labelled class vs predicted class; click a cell

#include "common/AttackClasses.h"

#include <QColor>
#include <QVector>
#include <QWidget>
#include <array>

// Short class names for tight spaces ("DoS/DDoS" for "DoS_DDoS") and one colour per class.
QString shortClassName(int cls);
QColor classColor(int cls);

class BarChart : public QWidget {
    Q_OBJECT
public:
    static constexpr int kNone = -1000000;

    struct Bar {
        int key = 0;                 // passed back in barClicked
        QString label;
        double total = 0;
        double flagged = -1;         // >= 0: draw this part in red (predicted attacks)
        QColor color = QColor("#5a5a62");
        QString tooltip;
    };

    explicit BarChart(QWidget* parent = nullptr);
    void setBars(const QVector<Bar>& bars);
    void setSelectedKey(int key);    // kNone = nothing selected
    void setEmptyText(const QString& text) { m_emptyText = text; update(); }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void barClicked(int key);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent*) override;

private:
    int barAt(const QPoint& pos) const;

    QVector<Bar> m_bars;
    int m_selected = kNone;
    int m_hover = -1;
    QString m_emptyText = "No flows match the filters";
};

class TimelineChart : public QWidget {
    Q_OBJECT
public:
    struct Bucket {
        int startMinute = 0;         // minutes since midnight
        int benign = 0;              // predicted BENIGN
        int flagged = 0;             // predicted as an attack class
    };

    explicit TimelineChart(QWidget* parent = nullptr);
    void setBuckets(const QVector<Bucket>& buckets, int bucketMinutes);
    void setSelection(int fromMinute, int toMinute);   // -1, -1 = none

    QSize sizeHint() const override { return {720, 190}; }
    QSize minimumSizeHint() const override { return {320, 160}; }

signals:
    void rangeSelected(int fromMinute, int toMinute);   // [from, to)
    void selectionCleared();

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent*) override;

private:
    QRectF plotRect() const;
    int bucketAt(qreal x) const;

    QVector<Bucket> m_buckets;
    int m_bucketMinutes = 10;
    int m_selFrom = -1, m_selTo = -1;
    int m_dragStart = -1, m_dragEnd = -1;   // bucket indexes while dragging
    int m_hover = -1;
};

class ConfusionMatrixView : public QWidget {
    Q_OBJECT
public:
    using Matrix = std::array<std::array<std::size_t, attack::kClassCount>, attack::kClassCount>;

    explicit ConfusionMatrixView(QWidget* parent = nullptr);
    void setMatrix(const Matrix& cells);
    // -1, -1 = none; one of them -1 = highlight a whole column (predicted) or row (label)
    void setSelectedCell(int actual, int predicted);

    QSize sizeHint() const override { return {620, 300}; }
    QSize minimumSizeHint() const override { return {520, 270}; }

signals:
    void cellClicked(int actual, int predicted);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent*) override;

private:
    QRectF cellRect(int row, int col) const;
    bool cellAt(const QPoint& pos, int& row, int& col) const;

    Matrix m_cells{};
    int m_selRow = -1, m_selCol = -1;
    int m_hoverRow = -1, m_hoverCol = -1;
};
