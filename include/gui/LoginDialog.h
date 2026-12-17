#pragma once
// LoginDialog: shown before the main window.
// Two views in one window: "Sign in" and "Create an account".
// Checks (see auth/AuthRules.h): @giki.edu.pk email only, password rules,
// lockout after repeated wrong passwords. "Remember me" pre-fills the email.

#include <QDateTime>
#include <QDialog>
#include <QVector>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;

namespace auth { class UserStore; }

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(auth::UserStore* store, QWidget* parent = nullptr);

    QString signedInEmail() const { return m_signedInEmail; }
    QString signedInName() const { return m_signedInName; }

    void showCreateAccount();   // open on the second view (also used for screenshots)
    void showSignIn();

private slots:
    void onSignIn();
    void onCreateAccount();
    void updateSignInState();
    void updateRegisterState();
    void tickLockout();

private:
    QWidget* buildSignInPage();
    QWidget* buildRegisterPage();
    QLabel* fieldLabel(const QString& text, QWidget* buddy);
    void setBanner(QLabel* banner, const QString& text, bool error);
    void setFieldState(QLineEdit* field, QLabel* hint, const QString& message, bool error);

    auth::UserStore* m_store;
    QStackedWidget* m_pages;

    // Sign in
    QLineEdit* m_email;
    QLabel* m_emailHint;
    QLineEdit* m_password;
    QCheckBox* m_showPassword;
    QCheckBox* m_remember;
    QLabel* m_signInBanner;
    QPushButton* m_signInButton;

    // Create account
    QLineEdit* m_name;
    QLabel* m_nameHint;
    QLineEdit* m_regEmail;
    QLabel* m_regEmailHint;
    QLineEdit* m_regPassword;
    QVector<QLabel*> m_rules;      // live checklist of password rules
    QLineEdit* m_confirm;
    QLabel* m_confirmHint;
    QLabel* m_registerBanner;
    QPushButton* m_registerButton;

    QTimer* m_lockTimer;
    QDateTime m_lockedUntil;
    QString m_lockedEmail;         // lockout is per account, not for the whole window
    QString m_signedInEmail;
    QString m_signedInName;
};
