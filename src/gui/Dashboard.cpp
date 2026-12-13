#include "gui/Dashboard.h"
#include "gui/Logo.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>

Dashboard::Dashboard(QWidget* parent) : QFrame(parent)
{
    setObjectName("Dashboard");

    auto* logo = new QLabel();
    logo->setPixmap(securoServLogo(88));
    logo->setFixedSize(44, 44);
    logo->setScaledContents(true);

    auto* title = new QLabel("SecuroServ");
    title->setObjectName("AppTitle");
    m_source = new QLabel();
    m_source->setObjectName("AppSub");

    auto* titles = new QVBoxLayout();
    titles->setSpacing(0);
    titles->addWidget(title);
    titles->addWidget(m_source);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(20, 14, 20, 14);
    row->setSpacing(12);
    row->addWidget(logo);
    row->addSpacing(4);
    row->addLayout(titles);
    row->addStretch();

    m_endpoints = makeCard("Endpoints", false, row);
    m_flows = makeCard("Flow records", false, row);
    m_protocols = makeCard("Protocols", false, row);
    m_flagged = makeCard("Flagged flows", true, row);
}

QLabel* Dashboard::makeCard(const QString& caption, bool alert, QLayout* into)
{
    auto* card = new QFrame();
    card->setObjectName("StatCard");
    card->setProperty("alert", alert);

    auto* value = new QLabel("–");
    value->setObjectName("StatValue");
    auto* label = new QLabel(caption);
    label->setObjectName("StatCaption");

    auto* v = new QVBoxLayout(card);
    v->setContentsMargins(16, 8, 16, 10);
    v->setSpacing(0);
    v->addWidget(value);
    v->addWidget(label);
    into->addWidget(card);
    return value;
}

void Dashboard::setSource(const QString& sourceDescription)
{
    m_source->setText(sourceDescription);
}

void Dashboard::setStats(int endpoints, int flows, int protocols, int flaggedFlows)
{
    const QLocale locale;
    m_endpoints->setText(locale.toString(endpoints));
    m_flows->setText(locale.toString(flows));
    m_protocols->setText(locale.toString(protocols));
    m_flagged->setText(locale.toString(flaggedFlows));
}
