#include "gui/DetailsPanel.h"

#include <QFormLayout>
#include <QLabel>
#include <QScrollArea>
#include <QStyle>
#include <QVBoxLayout>

DetailsPanel::DetailsPanel(QWidget* parent) : QFrame(parent)
{
    setObjectName("DetailsPanel");
    setMinimumWidth(280);

    m_title = new QLabel(this);
    m_title->setObjectName("PanelTitle");
    m_heading = new QLabel(this);
    m_heading->setObjectName("DetailsHeading");
    m_heading->setWordWrap(true);
    m_heading->setTextInteractionFlags(Qt::TextSelectableByMouse);   // IPs can be copied
    m_subheading = new QLabel(this);
    m_subheading->setObjectName("DetailsSub");
    m_subheading->setWordWrap(true);

    m_form = new QFormLayout();
    m_form->setHorizontalSpacing(16);
    m_form->setVerticalSpacing(8);
    m_form->setLabelAlignment(Qt::AlignLeft);
    m_form->setRowWrapPolicy(QFormLayout::WrapLongRows);

    m_note = new QLabel(this);
    m_note->setObjectName("Note");
    m_note->setWordWrap(true);

    // Contents scroll when they are taller than the panel (e.g. the model overview).
    auto* inner = new QWidget();
    inner->setObjectName("DetailsInner");
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName("DetailsScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(inner);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(1, 1, 1, 1);
    outer->addWidget(scroll);

    auto* layout = new QVBoxLayout(inner);
    layout->setContentsMargins(18, 16, 18, 18);
    layout->setSpacing(6);
    layout->addWidget(m_title);
    layout->addWidget(m_heading);
    layout->addWidget(m_subheading);
    layout->addSpacing(10);
    layout->addLayout(m_form);
    layout->addSpacing(10);
    layout->addWidget(m_note);
    layout->addStretch();
}

void DetailsPanel::setDetails(const QString& panelTitle, const QString& heading, const QString& subheading,
                              const Rows& rows, const QString& note, bool alert)
{
    m_title->setText(panelTitle);
    m_heading->setText(heading);
    m_subheading->setText(subheading);
    m_subheading->setVisible(!subheading.isEmpty());

    // Re-apply the stylesheet so the [alert="true"] rule updates.
    m_heading->setProperty("alert", alert);
    m_heading->style()->unpolish(m_heading);
    m_heading->style()->polish(m_heading);

    while (m_form->rowCount() > 0)
        m_form->removeRow(0);
    for (const auto& row : rows) {
        auto* key = new QLabel(row.first);
        key->setObjectName("FormKey");
        auto* value = new QLabel(row.second);
        value->setObjectName("FormValue");
        // Values are short or split with \n; word wrap inside a form layout can clip the last line.
        value->setWordWrap(false);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_form->addRow(key, value);
    }

    m_note->setText(note);
    m_note->setVisible(!note.isEmpty());
}
