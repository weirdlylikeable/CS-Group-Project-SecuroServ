#include "auth/AuthRules.h"

#include <QRegularExpression>

namespace auth {

QStringList allowedEmailDomains()
{
    return {"giki.edu.pk"};
}

QString normalizeEmail(const QString& email)
{
    return email.trimmed().toLower();
}

EmailProblem checkEmail(const QString& email, const QStringList& allowed)
{
    const QString e = normalizeEmail(email);
    if (e.isEmpty())
        return EmailProblem::Empty;

    // local part: letters, digits and . _ % + - ; no dot at either end, no ".."
    static const QRegularExpression pattern(
        QStringLiteral("^[a-z0-9](?:[a-z0-9._%+-]{0,62}[a-z0-9])?@([a-z0-9-]+(?:\\.[a-z0-9-]+)+)$"));
    const QRegularExpressionMatch m = pattern.match(e);
    if (!m.hasMatch() || e.contains(QStringLiteral("..")))
        return EmailProblem::BadFormat;

    const QString domain = m.captured(1);
    for (const QString& d : allowed)
        if (domain == d.toLower())
            return EmailProblem::None;
    return EmailProblem::WrongDomain;
}

QString emailProblemText(EmailProblem problem, const QStringList& allowed)
{
    QStringList shown;
    for (const QString& d : allowed)
        shown << "@" + d;
    switch (problem) {
    case EmailProblem::None:        return QString();
    case EmailProblem::Empty:       return QStringLiteral("Enter your email address.");
    case EmailProblem::BadFormat:   return QStringLiteral("That doesn't look like an email address.");
    case EmailProblem::WrongDomain: return QStringLiteral("Only %1 addresses can sign in.").arg(shown.join(", "));
    }
    return QString();
}

PasswordCheck checkPassword(const QString& password, const QString& email)
{
    PasswordCheck c;
    c.longEnough = password.size() >= kMinPasswordLength;
    for (const QChar ch : password) {
        if (ch.isSpace())        c.noSpaces = false;
        else if (ch.isUpper())   c.hasUpper = true;
        else if (ch.isLower())   c.hasLower = true;
        else if (ch.isDigit())   c.hasDigit = true;
        else                     c.hasSymbol = true;
    }
    const QString name = normalizeEmail(email).section('@', 0, 0);
    if (name.size() >= 3 && password.toLower().contains(name))
        c.avoidsEmailName = false;
    return c;
}

QString checkName(const QString& name)
{
    const QString n = name.simplified();
    if (n.size() < 2)
        return QStringLiteral("Enter your full name.");
    if (n.size() > 80)
        return QStringLiteral("Keep the name under 80 characters.");
    return QString();
}

} // namespace auth
