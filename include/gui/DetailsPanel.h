#pragma once
// DetailsPanel: shows facts about whatever is selected in the graph,
// or the model overview when nothing is selected.

#include <QFrame>
#include <QPair>
#include <QString>
#include <QVector>

class QLabel;
class QFormLayout;

class DetailsPanel : public QFrame {
    Q_OBJECT
public:
    using Rows = QVector<QPair<QString, QString>>;   // (label, value)

    explicit DetailsPanel(QWidget* parent = nullptr);

    // heading: big line (an IP or "A ↔ B"); subheading: one short line;
    // rows: label/value pairs; note: optional caveat in a red-edged box.
    void setDetails(const QString& panelTitle, const QString& heading, const QString& subheading,
                    const Rows& rows, const QString& note, bool alert);

private:
    QLabel* m_title;
    QLabel* m_heading;
    QLabel* m_subheading;
    QFormLayout* m_form;
    QLabel* m_note;
};
