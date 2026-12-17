#pragma once
// AuthRules: the checks a sign-in or new account must pass.
// Pure functions with no windows involved, so they are easy to unit-test
// (see tests/auth/test_auth.cpp) and the web login (web/login.html) mirrors them.

#include <QString>
#include <QStringList>

namespace auth {

// Email domains allowed to sign in. Exact match only: "giki.edu.pk" does not
// also allow "students.giki.edu.pk". Add more domains here if needed.
QStringList allowedEmailDomains();

// Trims spaces and lower-cases, so "  Ali@GIKI.edu.pk " == "ali@giki.edu.pk".
QString normalizeEmail(const QString& email);

enum class EmailProblem { None, Empty, BadFormat, WrongDomain };

EmailProblem checkEmail(const QString& email, const QStringList& allowed = allowedEmailDomains());
QString emailProblemText(EmailProblem problem, const QStringList& allowed = allowedEmailDomains());

constexpr int kMinPasswordLength = 10;

struct PasswordCheck {
    bool longEnough = false;       // at least kMinPasswordLength characters
    bool hasUpper = false;
    bool hasLower = false;
    bool hasDigit = false;
    bool hasSymbol = false;        // anything that is not a letter, digit or space
    bool noSpaces = true;
    bool avoidsEmailName = true;   // does not contain the part of the email before @

    bool ok() const
    {
        return longEnough && hasUpper && hasLower && hasDigit && hasSymbol && noSpaces && avoidsEmailName;
    }
};

PasswordCheck checkPassword(const QString& password, const QString& email = QString());

// Empty string when the name is acceptable, otherwise a short message.
QString checkName(const QString& name);

} // namespace auth
