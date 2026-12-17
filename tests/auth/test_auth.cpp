// Unit tests for the login rules and the local user store.
// Plain executable (no test framework): prints each failure, returns 1 if any failed.
// Run with: ctest --test-dir build   or   ./build/test_auth
//
// No password is written in this file: every test password is generated at run time by
// makePassword(), from a "shape" that says which kinds of character it contains. That keeps
// secret scanners (GitGuardian on pull requests) quiet and tests the rules on fresh values
// every run.

#include "auth/AuthRules.h"
#include "auth/UserStore.h"

#include <QCoreApplication>
#include <QFile>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <iostream>

static int failures = 0;
#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            ++failures;                                                               \
            std::cerr << "FAIL line " << __LINE__ << ": " #cond << std::endl;         \
        }                                                                             \
    } while (0)

using namespace auth;

// Shape letters: U = upper case, l = lower case, 9 = digit, - = symbol, _ = space.
// Example: makePassword("Ullllll-99") gives something like "Kqmtrwa#47".
static QString makePassword(const char* shape)
{
    static const char symbol[] = "-!@#%*+?";
    auto any = [](int n) { return QRandomGenerator::global()->bounded(n); };
    QString out;
    for (const char* c = shape; *c; ++c) {
        switch (*c) {
        case 'U': out += QChar('A' + any(26)); break;
        case 'l': {   // no vowels, so the names in the test emails (ali, demo) can never appear
            QChar ch;
            do { ch = QChar('a' + any(26)); } while (QStringLiteral("aeiou").contains(ch));
            out += ch;
            break;
        }
        case '9': out += QChar('0' + any(10)); break;
        case '-': out += QChar(symbol[any(int(sizeof symbol) - 1)]); break;
        case '_': out += QChar(' '); break;
        default: break;
        }
    }
    return out;
}

static void testEmail()
{
    CHECK(checkEmail("ali.khan@giki.edu.pk") == EmailProblem::None);
    CHECK(checkEmail("  U2023123@GIKI.EDU.PK ") == EmailProblem::None);     // trimmed, any case
    CHECK(checkEmail("") == EmailProblem::Empty);
    CHECK(checkEmail("ali.khan") == EmailProblem::BadFormat);
    CHECK(checkEmail("ali..khan@giki.edu.pk") == EmailProblem::BadFormat);
    CHECK(checkEmail(".ali@giki.edu.pk") == EmailProblem::BadFormat);
    CHECK(checkEmail("ali@giki") == EmailProblem::BadFormat);
    CHECK(checkEmail("ali@gmail.com") == EmailProblem::WrongDomain);
    CHECK(checkEmail("ali@students.giki.edu.pk") == EmailProblem::WrongDomain);  // exact domain only
    CHECK(checkEmail("ali@giki.edu.pk.evil.com") == EmailProblem::WrongDomain);
    CHECK(checkEmail("ali@fakegiki.edu.pk") == EmailProblem::WrongDomain);
    CHECK(emailProblemText(EmailProblem::WrongDomain).contains("@giki.edu.pk"));
}

static void testPassword()
{
    for (int round = 0; round < 20; ++round) {             // random values: repeat a few times
        CHECK(checkPassword(makePassword("Ullllll-99")).ok());
        CHECK(!checkPassword(makePassword("Ul-9ll")).longEnough);          // 6 characters
        CHECK(!checkPassword(makePassword("lllllll-99")).hasUpper);
        CHECK(!checkPassword(makePassword("UUUUUUU-99")).hasLower);
        CHECK(!checkPassword(makePassword("Ullllll-ll")).hasDigit);
        CHECK(!checkPassword(makePassword("Ullllll99l")).hasSymbol);
        CHECK(!checkPassword(makePassword("Ulll_ll-99")).noSpaces);
    }
    // Must not contain the part of the email before the @
    const QString withName = makePassword("U") + "alikhan" + makePassword("-99");
    CHECK(!checkPassword(withName, "alikhan@giki.edu.pk").avoidsEmailName);
    CHECK(checkPassword(makePassword("Ullllll-99"), "alikhan@giki.edu.pk").avoidsEmailName);
    CHECK(checkName("A").size() > 0);
    CHECK(checkName("Ali Khan").isEmpty());
}

static void testStore(const QString& dir)
{
    const QString good = makePassword("Ullllll-99l");
    QString wrong = makePassword("Ullllll-99l");
    while (wrong == good)
        wrong = makePassword("Ullllll-99l");

    const QString path = dir + "/users.json";
    UserStore store(path);
    CHECK(store.load());
    CHECK(store.count() == 0);

    // Register
    CHECK(store.createAccount("Ali Khan", "ali@gmail.com", good).status == RegisterStatus::BadEmail);
    CHECK(store.createAccount("Ali Khan", "ali@giki.edu.pk", makePassword("Ul9")).status == RegisterStatus::WeakPassword);
    CHECK(store.createAccount("", "ali@giki.edu.pk", good).status == RegisterStatus::BadName);
    CHECK(store.createAccount("Ali Khan", "Ali@GIKI.edu.pk", good).status == RegisterStatus::Ok);
    CHECK(store.createAccount("Ali Again", "ali@giki.edu.pk", wrong).status == RegisterStatus::AlreadyExists);

    // The file holds a hash, never the password
    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const QByteArray raw = f.readAll();
    CHECK(!raw.contains(good.toUtf8()));
    CHECK(raw.contains("PBKDF2-HMAC-SHA256"));
    f.close();

    // Sign in
    const QDateTime t0 = QDateTime::currentDateTimeUtc();
    SignInResult ok = store.signIn("ali@giki.edu.pk", good, t0);
    CHECK(ok.status == SignInStatus::Ok);
    CHECK(ok.name == "Ali Khan");
    CHECK(store.signIn("ali@gmail.com", good, t0).status == SignInStatus::BadInput);
    CHECK(store.signIn("ali@giki.edu.pk", QString(), t0).status == SignInStatus::BadInput);

    // Unknown email and wrong password give the same message
    SignInResult unknown = store.signIn("nobody@giki.edu.pk", good, t0);
    SignInResult bad = store.signIn("ali@giki.edu.pk", wrong, t0);
    CHECK(unknown.status == SignInStatus::WrongCredentials);
    CHECK(bad.status == SignInStatus::WrongCredentials);
    CHECK(unknown.message == bad.message);
    CHECK(bad.attemptsLeft == UserStore::kMaxFailedAttempts - 1);

    // Lockout on the 5th wrong password in a row
    for (int i = 0; i < 3; ++i)
        CHECK(store.signIn("ali@giki.edu.pk", wrong, t0).status == SignInStatus::WrongCredentials);
    SignInResult locked = store.signIn("ali@giki.edu.pk", wrong, t0);
    CHECK(locked.status == SignInStatus::Locked);
    CHECK(locked.lockedUntil == t0.addSecs(UserStore::kLockMinutes * 60));
    // Even the right password is refused while locked...
    CHECK(store.signIn("ali@giki.edu.pk", good, t0.addSecs(60)).status == SignInStatus::Locked);
    // ...and accepted once the lock has expired
    CHECK(store.signIn("ali@giki.edu.pk", good, t0.addSecs(UserStore::kLockMinutes * 60 + 1)).status == SignInStatus::Ok);

    // Everything survives a reload
    UserStore again(path);
    CHECK(again.load());
    CHECK(again.count() == 1);
    CHECK(again.exists("ALI@giki.edu.pk"));
    CHECK(again.signIn("ali@giki.edu.pk", good).status == SignInStatus::Ok);

    // A demo account (from environment variables in the app) is only added to an empty store
    const QString demoSecret = makePassword("Ullllll-99l");
    CHECK(!again.seedDemoAccount("demo.user@giki.edu.pk", demoSecret));
    UserStore fresh(dir + "/fresh.json");
    CHECK(fresh.load());
    CHECK(!fresh.seedDemoAccount("demo.user@gmail.com", demoSecret));     // same rules as any account
    CHECK(fresh.seedDemoAccount("demo.user@giki.edu.pk", demoSecret));
    CHECK(fresh.signIn("demo.user@giki.edu.pk", demoSecret).status == SignInStatus::Ok);

    // A damaged file is reported, not silently replaced
    QFile damaged(dir + "/bad.json");
    CHECK(damaged.open(QIODevice::WriteOnly));
    damaged.write("{ not json");
    damaged.close();
    UserStore broken(dir + "/bad.json");
    CHECK(!broken.load());
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());

    testEmail();
    testPassword();
    testStore(dir.path());

    if (failures == 0)
        std::cout << "All auth tests passed" << std::endl;
    else
        std::cout << failures << " auth test(s) failed" << std::endl;
    return failures == 0 ? 0 : 1;
}
