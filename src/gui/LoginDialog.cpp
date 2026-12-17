#include "gui/LoginDialog.h"
#include "gui/Logo.h"

#include "auth/AuthRules.h"
#include "auth/UserStore.h"

#include <QApplication>
#include <QCheckBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

namespace {

// Left-hand panel: logo, name and a small drawn network with one flagged link.
class BrandPanel : public QWidget {
public:
    explicit BrandPanel(QWidget* parent = nullptr) : QWidget(parent) { setMinimumWidth(340); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();

        // Black ground with a dim red glow low on the right
        p.fillRect(r, QColor("#0b0b0c"));
        QRadialGradient glow(r.width() * 0.75, r.height() * 0.78, r.width() * 0.75);
        glow.setColorAt(0, QColor(225, 6, 0, 70));
        glow.setColorAt(1, QColor(225, 6, 0, 0));
        p.fillRect(r, glow);

        // Network: points on two rings, linked to neighbours; one red link
        const QPointF c(r.width() * 0.56, r.height() * 0.52);
        const qreal R = std::min(r.width(), r.height()) * 0.30;
        QVector<QPointF> pts;
        for (int i = 0; i < 11; ++i) {
            const qreal a = 2 * M_PI * i / 11 - M_PI / 2;
            pts << c + QPointF(std::cos(a) * R, std::sin(a) * R * 0.82);
        }
        for (int i = 0; i < 5; ++i) {
            const qreal a = 2 * M_PI * i / 5 + 0.4;
            pts << c + QPointF(std::cos(a) * R * 0.45, std::sin(a) * R * 0.38);
        }
        p.setPen(QPen(QColor(90, 90, 98, 150), 1.4));
        for (int i = 0; i < 11; ++i) {
            p.drawLine(pts[i], pts[(i + 1) % 11]);
            p.drawLine(pts[i], pts[11 + i % 5]);
        }
        for (int i = 11; i < 16; ++i)
            p.drawLine(pts[i], pts[11 + (i - 10) % 5]);

        const QPointF from = pts[8], to = pts[12];
        p.setPen(QPen(QColor("#e10600"), 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(from, to);
        p.drawLine(from, pts[2]);

        p.setPen(Qt::NoPen);
        for (int i = 0; i < pts.size(); ++i) {
            const bool hot = (pts[i] == from || pts[i] == to || i == 2);
            p.setBrush(hot ? QColor("#e10600") : QColor("#d7d7db"));
            p.drawEllipse(pts[i], hot ? 6.5 : 4, hot ? 6.5 : 4);
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(225, 6, 0, 120), 2));
        p.drawEllipse(to, 13, 13);

        // Logo and name
        const int m = 34;
        p.drawPixmap(QRect(m, m, 40, 40), securoServLogo(80));
        QFont title = font();
        title.setPointSizeF(17);
        title.setBold(true);
        p.setFont(title);
        p.setPen(Qt::white);
        p.drawText(QRectF(m + 52, m, 300, 40), Qt::AlignVCenter | Qt::AlignLeft, "SecuroServ");

        // Bottom text
        QFont big = font();
        big.setPointSizeF(15);
        big.setBold(true);
        p.setFont(big);
        p.drawText(QRectF(m, r.height() - 128, r.width() - 2 * m, 56), Qt::TextWordWrap | Qt::AlignBottom,
                   "Network flow explorer");
        QFont small = font();
        small.setPointSizeF(9.5);
        p.setFont(small);
        p.setPen(QColor("#a3a3aa"));
        p.drawText(QRectF(m, r.height() - 68, r.width() - 2 * m, 40), Qt::TextWordWrap,
                   "For GIKI accounts only. Sign in with your @giki.edu.pk email.");
    }
};

void repolish(QWidget* w)
{
    w->style()->unpolish(w);
    w->style()->polish(w);
}

QPushButton* linkButton(const QString& text)
{
    auto* b = new QPushButton(text);
    b->setObjectName("LinkButton");
    b->setCursor(Qt::PointingHandCursor);
    b->setFlat(true);
    return b;
}

QLabel* hintLabel()
{
    auto* l = new QLabel();
    l->setObjectName("FieldHint");
    l->setWordWrap(true);
    l->setVisible(false);
    return l;
}

const char* kRuleText[] = {
    "At least 10 characters",
    "An upper-case letter",
    "A lower-case letter",
    "A number",
    "A symbol, such as - ! @ #",
    "No spaces, and not your email name",
};

} // namespace

LoginDialog::LoginDialog(auth::UserStore* store, QWidget* parent)
    : QDialog(parent), m_store(store), m_lockTimer(new QTimer(this))
{
    setObjectName("LoginDialog");
    setWindowTitle("Sign in — SecuroServ");
    setModal(true);
    resize(940, 640);
    setMinimumSize(760, 600);

    m_pages = new QStackedWidget();
    m_pages->addWidget(buildSignInPage());
    m_pages->addWidget(buildRegisterPage());

    auto* formSide = new QWidget();
    formSide->setObjectName("LoginForm");
    auto* formLayout = new QVBoxLayout(formSide);
    formLayout->setContentsMargins(48, 40, 48, 28);
    formLayout->addWidget(m_pages, 1);
    auto* note = new QLabel("Prototype: accounts are stored on this computer only. "
                            "Use a new password, not your GIKI portal password.");
    note->setObjectName("LoginNote");
    note->setWordWrap(true);
    formLayout->addWidget(note);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    row->addWidget(new BrandPanel(), 4);
    row->addWidget(formSide, 5);

    m_lockTimer->setInterval(1000);
    connect(m_lockTimer, &QTimer::timeout, this, &LoginDialog::tickLockout);

    // Remember me
    QSettings settings;
    const bool remember = settings.value("login/remember", false).toBool();
    m_remember->setChecked(remember);
    if (remember)
        m_email->setText(settings.value("login/email").toString());
    if (m_email->text().isEmpty())
        m_email->setFocus();
    else
        m_password->setFocus();
    updateSignInState();
    updateRegisterState();
}

QLabel* LoginDialog::fieldLabel(const QString& text, QWidget* buddy)
{
    auto* l = new QLabel(text);
    l->setObjectName("FieldLabel");
    l->setBuddy(buddy);
    return l;
}

QWidget* LoginDialog::buildSignInPage()
{
    auto* page = new QWidget();
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);

    auto* title = new QLabel("Sign in");
    title->setObjectName("LoginTitle");
    auto* sub = new QLabel("Use your @giki.edu.pk email and SecuroServ password.");
    sub->setObjectName("LoginSub");
    sub->setWordWrap(true);

    m_email = new QLineEdit();
    m_email->setObjectName("signInEmail");
    m_email->setPlaceholderText("name@giki.edu.pk");
    m_email->setClearButtonEnabled(true);
    m_emailHint = hintLabel();

    m_password = new QLineEdit();
    m_password->setObjectName("signInPassword");
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setPlaceholderText("Password");

    m_showPassword = new QCheckBox("Show password");
    m_remember = new QCheckBox("Remember me");
    auto* checks = new QHBoxLayout();
    checks->addWidget(m_showPassword);
    checks->addStretch();
    checks->addWidget(m_remember);

    m_signInBanner = new QLabel();
    m_signInBanner->setObjectName("FormBanner");
    m_signInBanner->setWordWrap(true);
    m_signInBanner->setVisible(false);

    m_signInButton = new QPushButton("Sign in");
    m_signInButton->setObjectName("Primary");
    m_signInButton->setDefault(true);
    m_signInButton->setCursor(Qt::PointingHandCursor);
    m_signInButton->setMinimumHeight(44);

    auto* create = linkButton("Create an account");
    auto* foot = new QHBoxLayout();
    auto* newHere = new QLabel("New to SecuroServ?");
    newHere->setObjectName("LoginSub");
    foot->addWidget(newHere);
    foot->addWidget(create);
    foot->addStretch();

    v->addWidget(title);
    v->addWidget(sub);
    v->addSpacing(22);
    v->addWidget(fieldLabel("Email", m_email));
    v->addWidget(m_email);
    v->addWidget(m_emailHint);
    v->addSpacing(10);
    v->addWidget(fieldLabel("Password", m_password));
    v->addWidget(m_password);
    v->addLayout(checks);
    v->addSpacing(10);
    v->addWidget(m_signInBanner);
    v->addWidget(m_signInButton);
    v->addSpacing(14);
    v->addLayout(foot);
    v->addStretch();

    connect(m_email, &QLineEdit::textChanged, this, &LoginDialog::updateSignInState);
    connect(m_password, &QLineEdit::textChanged, this, &LoginDialog::updateSignInState);
    connect(m_showPassword, &QCheckBox::toggled, this, [this](bool on) {
        m_password->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(m_signInButton, &QPushButton::clicked, this, &LoginDialog::onSignIn);
    connect(m_password, &QLineEdit::returnPressed, this, &LoginDialog::onSignIn);
    connect(create, &QPushButton::clicked, this, &LoginDialog::showCreateAccount);
    return page;
}

QWidget* LoginDialog::buildRegisterPage()
{
    auto* page = new QWidget();
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(6);

    auto* title = new QLabel("Create an account");
    title->setObjectName("LoginTitle");
    auto* sub = new QLabel("Only @giki.edu.pk email addresses can register.");
    sub->setObjectName("LoginSub");

    m_name = new QLineEdit();
    m_name->setObjectName("registerName");
    m_name->setPlaceholderText("Full name");
    m_nameHint = hintLabel();
    m_regEmail = new QLineEdit();
    m_regEmail->setObjectName("registerEmail");
    m_regEmail->setPlaceholderText("name@giki.edu.pk");
    m_regEmailHint = hintLabel();
    m_regPassword = new QLineEdit();
    m_regPassword->setObjectName("registerPassword");
    m_regPassword->setEchoMode(QLineEdit::Password);
    m_regPassword->setPlaceholderText("Choose a password");
    m_confirm = new QLineEdit();
    m_confirm->setObjectName("registerConfirm");
    m_confirm->setEchoMode(QLineEdit::Password);
    m_confirm->setPlaceholderText("Type it again");
    m_confirmHint = hintLabel();

    // Two columns of rules under the password
    auto* rules = new QGridLayout();
    rules->setHorizontalSpacing(16);
    rules->setVerticalSpacing(2);
    for (int i = 0; i < 6; ++i) {
        auto* l = new QLabel();
        l->setObjectName("Rule");
        m_rules << l;
        rules->addWidget(l, i / 2, i % 2);
    }

    m_registerBanner = new QLabel();
    m_registerBanner->setObjectName("FormBanner");
    m_registerBanner->setWordWrap(true);
    m_registerBanner->setVisible(false);

    m_registerButton = new QPushButton("Create account");
    m_registerButton->setObjectName("Primary");
    m_registerButton->setCursor(Qt::PointingHandCursor);
    m_registerButton->setMinimumHeight(44);

    auto* back = linkButton("Sign in");
    auto* foot = new QHBoxLayout();
    auto* have = new QLabel("Already have an account?");
    have->setObjectName("LoginSub");
    foot->addWidget(have);
    foot->addWidget(back);
    foot->addStretch();

    v->addWidget(title);
    v->addWidget(sub);
    v->addSpacing(14);
    v->addWidget(fieldLabel("Full name", m_name));
    v->addWidget(m_name);
    v->addWidget(m_nameHint);
    v->addSpacing(6);
    v->addWidget(fieldLabel("Email", m_regEmail));
    v->addWidget(m_regEmail);
    v->addWidget(m_regEmailHint);
    v->addSpacing(6);
    v->addWidget(fieldLabel("Password", m_regPassword));
    v->addWidget(m_regPassword);
    v->addLayout(rules);
    v->addSpacing(6);
    v->addWidget(fieldLabel("Confirm password", m_confirm));
    v->addWidget(m_confirm);
    v->addWidget(m_confirmHint);
    v->addSpacing(10);
    v->addWidget(m_registerBanner);
    v->addWidget(m_registerButton);
    v->addSpacing(10);
    v->addLayout(foot);
    v->addStretch();

    for (QLineEdit* e : {m_name, m_regEmail, m_regPassword, m_confirm})
        connect(e, &QLineEdit::textChanged, this, &LoginDialog::updateRegisterState);
    connect(m_confirm, &QLineEdit::returnPressed, this, &LoginDialog::onCreateAccount);
    connect(m_registerButton, &QPushButton::clicked, this, &LoginDialog::onCreateAccount);
    connect(back, &QPushButton::clicked, this, &LoginDialog::showSignIn);
    return page;
}

void LoginDialog::showCreateAccount()
{
    m_pages->setCurrentIndex(1);
    m_signInButton->setDefault(false);
    m_registerButton->setDefault(true);
    if (m_regEmail->text().isEmpty() && auth::checkEmail(m_email->text()) == auth::EmailProblem::None)
        m_regEmail->setText(m_email->text());
    setWindowTitle("Create account — SecuroServ");
    m_name->setFocus();
}

void LoginDialog::showSignIn()
{
    m_pages->setCurrentIndex(0);
    m_registerButton->setDefault(false);
    m_signInButton->setDefault(true);
    setWindowTitle("Sign in — SecuroServ");
    m_email->text().isEmpty() ? m_email->setFocus() : m_password->setFocus();
}

void LoginDialog::setBanner(QLabel* banner, const QString& text, bool error)
{
    banner->setText(text);
    banner->setProperty("error", error);
    repolish(banner);
    banner->setVisible(!text.isEmpty());
}

void LoginDialog::setFieldState(QLineEdit* field, QLabel* hint, const QString& message, bool error)
{
    field->setProperty("invalid", error);
    repolish(field);
    hint->setText(message);
    hint->setProperty("error", error);
    repolish(hint);
    hint->setVisible(!message.isEmpty());
}

void LoginDialog::updateSignInState()
{
    const QString email = m_email->text();
    const auth::EmailProblem ep = auth::checkEmail(email);
    // Only complain once the address looks finished (has @ and a dot after it).
    const bool finished = email.contains('@') && email.section('@', 1).contains('.');
    const bool showError = (ep == auth::EmailProblem::WrongDomain) ||
                           (ep == auth::EmailProblem::BadFormat && finished);
    setFieldState(m_email, m_emailHint, showError ? auth::emailProblemText(ep) : QString(), showError);

    const bool locked = m_lockedUntil.isValid() && QDateTime::currentDateTimeUtc() < m_lockedUntil &&
                        auth::normalizeEmail(email) == m_lockedEmail;
    if (m_lockTimer->isActive() && !locked && m_signInBanner->property("error").toBool())
        setBanner(m_signInBanner, QString(), false);
    m_signInButton->setEnabled(!locked && ep == auth::EmailProblem::None && !m_password->text().isEmpty());
    if (locked && m_lockTimer->isActive())
        tickLockout();
}

void LoginDialog::updateRegisterState()
{
    // Name
    const QString nameProblem = m_name->text().isEmpty() ? QString() : auth::checkName(m_name->text());
    setFieldState(m_name, m_nameHint, nameProblem, !nameProblem.isEmpty());

    // Email: domain shown live, plus "already registered"
    const QString email = m_regEmail->text();
    const auth::EmailProblem ep = auth::checkEmail(email);
    const bool finished = email.contains('@') && email.section('@', 1).contains('.');
    QString emailMsg;
    bool emailErr = false;
    if (ep == auth::EmailProblem::WrongDomain || (ep == auth::EmailProblem::BadFormat && finished)) {
        emailMsg = auth::emailProblemText(ep);
        emailErr = true;
    } else if (ep == auth::EmailProblem::None && m_store->exists(email)) {
        emailMsg = "This email already has an account. Sign in instead.";
        emailErr = true;
    }
    setFieldState(m_regEmail, m_regEmailHint, emailMsg, emailErr);

    // Password checklist
    const QString pw = m_regPassword->text();
    const auth::PasswordCheck pc = auth::checkPassword(pw, email);
    const bool met[] = {pc.longEnough, pc.hasUpper, pc.hasLower, pc.hasDigit, pc.hasSymbol,
                        pc.noSpaces && pc.avoidsEmailName && !pw.isEmpty()};
    for (int i = 0; i < 6; ++i) {
        m_rules[i]->setText(QString(met[i] ? "✓  " : "•  ") + kRuleText[i]);
        m_rules[i]->setProperty("met", met[i]);
        repolish(m_rules[i]);
    }

    // Confirm
    const bool mismatch = !m_confirm->text().isEmpty() && m_confirm->text() != pw;
    setFieldState(m_confirm, m_confirmHint, mismatch ? "The passwords don't match." : QString(), mismatch);

    m_registerButton->setEnabled(auth::checkName(m_name->text()).isEmpty() && ep == auth::EmailProblem::None &&
                                 !m_store->exists(email) && pc.ok() && !m_confirm->text().isEmpty() && !mismatch);
}

void LoginDialog::onSignIn()
{
    if (!m_signInButton->isEnabled())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auth::SignInResult r = m_store->signIn(m_email->text(), m_password->text());
    QApplication::restoreOverrideCursor();

    switch (r.status) {
    case auth::SignInStatus::Ok:
    case auth::SignInStatus::SaveFailed: {
        QSettings settings;
        settings.setValue("login/remember", m_remember->isChecked());
        if (m_remember->isChecked())
            settings.setValue("login/email", auth::normalizeEmail(m_email->text()));
        else
            settings.remove("login/email");
        m_signedInEmail = auth::normalizeEmail(m_email->text());
        m_signedInName = r.name;
        m_password->clear();
        accept();
        return;
    }
    case auth::SignInStatus::Locked:
        m_lockedUntil = r.lockedUntil;
        m_lockedEmail = auth::normalizeEmail(m_email->text());
        m_password->clear();
        tickLockout();
        m_lockTimer->start();
        return;
    case auth::SignInStatus::WrongCredentials: {
        QString msg = r.message;
        if (r.attemptsLeft > 0 && r.attemptsLeft <= 2)
            msg += QString(" %1 more wrong attempt%2 will lock the account for %3 minutes.")
                       .arg(r.attemptsLeft).arg(r.attemptsLeft == 1 ? "" : "s").arg(auth::UserStore::kLockMinutes);
        setBanner(m_signInBanner, msg, true);
        m_password->selectAll();
        m_password->setFocus();
        return;
    }
    case auth::SignInStatus::BadInput:
        setBanner(m_signInBanner, r.message, true);
        return;
    }
}

void LoginDialog::tickLockout()
{
    const qint64 left = QDateTime::currentDateTimeUtc().secsTo(m_lockedUntil);
    if (left <= 0) {
        m_lockTimer->stop();
        m_lockedUntil = QDateTime();
        m_lockedEmail.clear();
        setBanner(m_signInBanner, "You can try again now.", false);
        updateSignInState();
        return;
    }
    if (auth::normalizeEmail(m_email->text()) != m_lockedEmail)
        return;   // a different account isn't locked
    setBanner(m_signInBanner,
              QString("Too many wrong passwords. Try again in %1:%2.")
                  .arg(left / 60).arg(left % 60, 2, 10, QChar('0')),
              true);
    m_signInButton->setEnabled(false);
}

void LoginDialog::onCreateAccount()
{
    if (!m_registerButton->isEnabled())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auth::RegisterResult r = m_store->createAccount(m_name->text(), m_regEmail->text(), m_regPassword->text());
    QApplication::restoreOverrideCursor();

    if (r.status != auth::RegisterStatus::Ok) {
        setBanner(m_registerBanner, r.message, true);
        return;
    }
    // Back to sign in with the new email filled in.
    m_email->setText(auth::normalizeEmail(m_regEmail->text()));
    m_password->clear();
    for (QLineEdit* e : {m_name, m_regEmail, m_regPassword, m_confirm})
        e->clear();
    setBanner(m_registerBanner, QString(), false);
    setBanner(m_signInBanner, r.message, false);
    showSignIn();
}
