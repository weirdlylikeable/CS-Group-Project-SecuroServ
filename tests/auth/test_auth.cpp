// Unit tests for the login rules and the local user store.
// Plain executable (no test framework): prints each failure, returns 1 if any failed.
// Run with: ctest --test-dir build   or   ./build/test_auth

#include "auth/AuthRules.h"
#include "auth/UserStore.h"

#include <QCoreApplication>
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
    CHECK(checkPassword("Secure-Flows-26").ok());
    CHECK(!checkPassword("Short-1a").longEnough);
    CHECK(!checkPassword("alllowercase-26").hasUpper);
    CHECK(!checkPassword("ALLUPPERCASE-26").hasLower);
    CHECK(!checkPassword("No-Digits-Here").hasDigit);
    CHECK(!checkPassword("NoSymbols2026x").hasSymbol);
    CHECK(!checkPassword("Has Space-2026").noSpaces);
    CHECK(!checkPassword("Alikhan-2026!", "alikhan@giki.edu.pk").avoidsEmailName);
    CHECK(checkPassword("Secure-Flows-26", "alikhan@giki.edu.pk").avoidsEmailName);
    CHECK(checkName("A").size() > 0);
    CHECK(checkName("Ali Khan").isEmpty());
}

static void testStore(const QString& dir)
{
    const QString path = dir + "/users.json";
    UserStore store(path);
    CHECK(store.load());
    CHECK(store.count() == 0);

    // Register
    CHECK(store.createAccount("Ali Khan", "ali@gmail.com", "Secure-Flows-26").status == RegisterStatus::BadEmail);
    CHECK(store.createAccount("Ali Khan", "ali@giki.edu.pk", "weak").status == RegisterStatus::WeakPassword);
    CHECK(store.createAccount("", "ali@giki.edu.pk", "Secure-Flows-26").status == RegisterStatus::BadName);
    CHECK(store.createAccount("Ali Khan", "Ali@GIKI.edu.pk", "Secure-Flows-26").status == RegisterStatus::Ok);
    CHECK(store.createAccount("Ali Again", "ali@giki.edu.pk", "Other-Pass-99").status == RegisterStatus::AlreadyExists);

    // The file holds a hash, never the password
    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const QByteArray raw = f.readAll();
    CHECK(!raw.contains("Secure-Flows-26"));
    CHECK(raw.contains("PBKDF2-HMAC-SHA256"));
    f.close();

    // Sign in
    const QDateTime t0 = QDateTime::currentDateTimeUtc();
    SignInResult ok = store.signIn("ali@giki.edu.pk", "Secure-Flows-26", t0);
    CHECK(ok.status == SignInStatus::Ok);
    CHECK(ok.name == "Ali Khan");
    CHECK(store.signIn("ali@gmail.com", "Secure-Flows-26", t0).status == SignInStatus::BadInput);
    CHECK(store.signIn("ali@giki.edu.pk", "", t0).status == SignInStatus::BadInput);

    // Unknown email and wrong password give the same message
    SignInResult unknown = store.signIn("nobody@giki.edu.pk", "Secure-Flows-26", t0);
    SignInResult wrong = store.signIn("ali@giki.edu.pk", "Wrong-Pass-11", t0);
    CHECK(unknown.status == SignInStatus::WrongCredentials);
    CHECK(wrong.status == SignInStatus::WrongCredentials);
    CHECK(unknown.message == wrong.message);
    CHECK(wrong.attemptsLeft == UserStore::kMaxFailedAttempts - 1);

    // Lockout on the 5th wrong password in a row
    for (int i = 0; i < 3; ++i)
        CHECK(store.signIn("ali@giki.edu.pk", "Wrong-Pass-11", t0).status == SignInStatus::WrongCredentials);
    SignInResult locked = store.signIn("ali@giki.edu.pk", "Wrong-Pass-11", t0);
    CHECK(locked.status == SignInStatus::Locked);
    CHECK(locked.lockedUntil == t0.addSecs(UserStore::kLockMinutes * 60));
    // Even the right password is refused while locked...
    CHECK(store.signIn("ali@giki.edu.pk", "Secure-Flows-26", t0.addSecs(60)).status == SignInStatus::Locked);
    // ...and accepted once the lock has expired
    CHECK(store.signIn("ali@giki.edu.pk", "Secure-Flows-26", t0.addSecs(UserStore::kLockMinutes * 60 + 1)).status == SignInStatus::Ok);

    // Everything survives a reload
    UserStore again(path);
    CHECK(again.load());
    CHECK(again.count() == 1);
    CHECK(again.exists("ALI@giki.edu.pk"));
    CHECK(again.signIn("ali@giki.edu.pk", "Secure-Flows-26").status == SignInStatus::Ok);

    // Demo account only seeds an empty store
    CHECK(!again.seedDemoAccount());
    UserStore fresh(dir + "/fresh.json");
    CHECK(fresh.load());
    CHECK(fresh.seedDemoAccount());
    CHECK(fresh.signIn(UserStore::kDemoEmail, UserStore::kDemoPassword).status == SignInStatus::Ok);

    // A damaged file is reported, not silently replaced
    QFile bad(dir + "/bad.json");
    CHECK(bad.open(QIODevice::WriteOnly));
    bad.write("{ not json");
    bad.close();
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
