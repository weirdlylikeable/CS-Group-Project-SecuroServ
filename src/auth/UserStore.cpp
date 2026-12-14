#include "auth/UserStore.h"
#include "auth/AuthRules.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>

namespace auth {

namespace {
// Compares every byte so the time taken does not reveal where a mismatch is.
bool sameBytes(const QByteArray& a, const QByteArray& b)
{
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

QByteArray randomSalt()
{
    QByteArray salt(16, Qt::Uninitialized);
    for (int i = 0; i < salt.size(); ++i)
        salt[i] = char(QRandomGenerator::system()->bounded(256));
    return salt;
}

QString when(const QDateTime& t) { return t.isValid() ? t.toString(Qt::ISODate) : QString(); }
QDateTime parse(const QString& s) { return s.isEmpty() ? QDateTime() : QDateTime::fromString(s, Qt::ISODate); }
}

UserStore::UserStore(const QString& filePath) : m_path(filePath) {}

QString UserStore::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/users.json";
}

QByteArray UserStore::derive(const QString& password, const QByteArray& salt, int iterations)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt,
                                              iterations, 32);
}

bool UserStore::load()
{
    m_users.clear();
    QFile f(m_path);
    if (!f.exists())
        return true;                      // first run: no accounts yet
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;
    for (const QJsonValue& v : doc.object().value("users").toArray()) {
        const QJsonObject o = v.toObject();
        UserAccount u;
        u.email = o.value("email").toString();
        u.name = o.value("name").toString();
        u.salt = QByteArray::fromBase64(o.value("salt").toString().toLatin1());
        u.hash = QByteArray::fromBase64(o.value("hash").toString().toLatin1());
        u.iterations = o.value("iterations").toInt();
        u.created = parse(o.value("created").toString());
        u.lastSignIn = parse(o.value("lastSignIn").toString());
        u.failedAttempts = o.value("failedAttempts").toInt();
        u.lockedUntil = parse(o.value("lockedUntil").toString());
        if (!u.email.isEmpty() && !u.hash.isEmpty() && u.iterations > 0)
            m_users.push_back(u);
    }
    return true;
}

bool UserStore::save() const
{
    QJsonArray users;
    for (const UserAccount& u : m_users) {
        users.append(QJsonObject{
            {"email", u.email},
            {"name", u.name},
            {"salt", QString::fromLatin1(u.salt.toBase64())},
            {"hash", QString::fromLatin1(u.hash.toBase64())},
            {"iterations", u.iterations},
            {"algorithm", "PBKDF2-HMAC-SHA256"},
            {"created", when(u.created)},
            {"lastSignIn", when(u.lastSignIn)},
            {"failedAttempts", u.failedAttempts},
            {"lockedUntil", when(u.lockedUntil)},
        });
    }
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile f(m_path);                  // writes to a temp file, then swaps it in
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(QJsonObject{{"version", 1}, {"users", users}}).toJson());
    return f.commit();
}

int UserStore::indexOf(const QString& email) const
{
    const QString e = normalizeEmail(email);
    for (int i = 0; i < m_users.size(); ++i)
        if (m_users[i].email == e)
            return i;
    return -1;
}

bool UserStore::exists(const QString& email) const
{
    return indexOf(email) >= 0;
}

RegisterResult UserStore::createAccount(const QString& name, const QString& email, const QString& password)
{
    const QString nameProblem = checkName(name);
    if (!nameProblem.isEmpty())
        return {RegisterStatus::BadName, nameProblem};
    const EmailProblem ep = checkEmail(email);
    if (ep != EmailProblem::None)
        return {RegisterStatus::BadEmail, emailProblemText(ep)};
    if (!checkPassword(password, email).ok())
        return {RegisterStatus::WeakPassword, QStringLiteral("The password doesn't meet every rule yet.")};
    if (exists(email))
        return {RegisterStatus::AlreadyExists, QStringLiteral("An account with this email already exists. Sign in instead.")};

    UserAccount u;
    u.email = normalizeEmail(email);
    u.name = name.simplified();
    u.salt = randomSalt();
    u.iterations = kIterations;
    u.hash = derive(password, u.salt, u.iterations);
    u.created = QDateTime::currentDateTimeUtc();
    m_users.push_back(u);
    if (!save()) {
        m_users.pop_back();
        return {RegisterStatus::SaveFailed, QStringLiteral("Couldn't save the account file at %1.").arg(m_path)};
    }
    return {RegisterStatus::Ok, QStringLiteral("Account created. Sign in to continue.")};
}

SignInResult UserStore::signIn(const QString& email, const QString& password, const QDateTime& now)
{
    SignInResult r;
    const EmailProblem ep = checkEmail(email);
    if (ep != EmailProblem::None) {
        r.status = SignInStatus::BadInput;
        r.message = emailProblemText(ep);
        return r;
    }
    if (password.isEmpty()) {
        r.status = SignInStatus::BadInput;
        r.message = QStringLiteral("Enter your password.");
        return r;
    }

    const int i = indexOf(email);
    if (i < 0) {
        // Do the same amount of work as a real check, and give the same message,
        // so the screen does not reveal which emails have accounts.
        derive(password, QByteArray(16, 'x'), kIterations);
        r.status = SignInStatus::WrongCredentials;
        r.message = QStringLiteral("Email or password is incorrect.");
        return r;
    }

    UserAccount& u = m_users[i];
    if (u.lockedUntil.isValid() && now < u.lockedUntil) {
        r.status = SignInStatus::Locked;
        r.lockedUntil = u.lockedUntil;
        r.message = QStringLiteral("Too many wrong passwords. This account is locked for a few minutes.");
        return r;
    }

    if (!sameBytes(derive(password, u.salt, u.iterations), u.hash)) {
        u.failedAttempts++;
        if (u.failedAttempts >= kMaxFailedAttempts) {
            u.failedAttempts = 0;
            u.lockedUntil = now.addSecs(kLockMinutes * 60);
            r.status = SignInStatus::Locked;
            r.lockedUntil = u.lockedUntil;
            r.message = QStringLiteral("Too many wrong passwords. This account is locked for %1 minutes.").arg(kLockMinutes);
        } else {
            r.status = SignInStatus::WrongCredentials;
            r.attemptsLeft = kMaxFailedAttempts - u.failedAttempts;
            r.message = QStringLiteral("Email or password is incorrect.");
        }
        save();
        return r;
    }

    u.failedAttempts = 0;
    u.lockedUntil = QDateTime();
    u.lastSignIn = now;
    r.status = save() ? SignInStatus::Ok : SignInStatus::SaveFailed;
    r.name = u.name;
    if (r.status == SignInStatus::SaveFailed)
        r.message = QStringLiteral("Signed in, but the account file couldn't be updated.");
    return r;
}

bool UserStore::seedDemoAccount()
{
    if (!m_users.isEmpty())
        return false;
    return createAccount(QStringLiteral("Demo User"), QString::fromLatin1(kDemoEmail),
                         QString::fromLatin1(kDemoPassword)).status == RegisterStatus::Ok;
}

} // namespace auth
