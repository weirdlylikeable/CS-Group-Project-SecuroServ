#pragma once
// UserStore: accounts saved in a JSON file on this computer.
//
// Passwords are never stored. Each account keeps a random salt and a
// PBKDF2-HMAC-SHA256 hash of the password. After kMaxFailedAttempts wrong
// passwords in a row the account is locked for kLockMinutes.
//
// File location (QStandardPaths::AppDataLocation):
//   Windows: %APPDATA%/SecuroServ Team/SecuroServ/users.json
//   Linux:   ~/.local/share/SecuroServ Team/SecuroServ/users.json
//
// Prototype only: a real deployment would check accounts on a server
// (for example the university's single sign-on), not in a local file.

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVector>

namespace auth {

struct UserAccount {
    QString email;            // normalised (lower case)
    QString name;
    QByteArray salt;
    QByteArray hash;
    int iterations = 0;
    QDateTime created;
    QDateTime lastSignIn;
    int failedAttempts = 0;
    QDateTime lockedUntil;    // invalid = not locked
};

enum class SignInStatus { Ok, BadInput, WrongCredentials, Locked, SaveFailed };

struct SignInResult {
    SignInStatus status = SignInStatus::BadInput;
    QString message;          // ready to show to the user
    QString name;             // filled when status == Ok
    QDateTime lockedUntil;    // filled when status == Locked
    int attemptsLeft = 0;     // filled when status == WrongCredentials for a known account
};

enum class RegisterStatus { Ok, BadName, BadEmail, WeakPassword, AlreadyExists, SaveFailed };

struct RegisterResult {
    RegisterStatus status = RegisterStatus::BadEmail;
    QString message;
};

class UserStore {
public:
    static constexpr int kMaxFailedAttempts = 5;
    static constexpr int kLockMinutes = 5;
    static constexpr int kIterations = 100000;

    explicit UserStore(const QString& filePath = defaultPath());
    static QString defaultPath();

    bool load();              // false if the file exists but cannot be read
    bool save() const;
    QString filePath() const { return m_path; }
    int count() const { return int(m_users.size()); }
    bool exists(const QString& email) const;

    RegisterResult createAccount(const QString& name, const QString& email, const QString& password);
    SignInResult signIn(const QString& email, const QString& password,
                        const QDateTime& now = QDateTime::currentDateTimeUtc());

    // Adds a first "Demo User" account when the store has no accounts yet, following the
    // same rules as any other account. main.cpp calls it only when the environment variables
    // SECUROSERV_DEMO_EMAIL and SECUROSERV_DEMO_PASSWORD are set, so no login is ever
    // written into the source code.
    bool seedDemoAccount(const QString& email, const QString& password);

private:
    int indexOf(const QString& email) const;
    static QByteArray derive(const QString& password, const QByteArray& salt, int iterations);

    QString m_path;
    QVector<UserAccount> m_users;
};

} // namespace auth
