// SecuroServ — entry point.
// Sets up the dark red/black theme and opens the main window with demo data.
//
// Start-up: sign-in window (LoginDialog) first, then the main window.
//
// Extra command-line options (handy for docs and CI):
//   --csv <file.csv>          open a CIC-IDS2017 flow CSV on start (instead of the demo data)
//   --skip-login              go straight to the main window (development only)
//   --screenshot <file.png>   save a picture of the main window and quit (skips sign-in)
//   --select-flagged          select the busiest flagged connection on start (Network explorer)
//   --size <WxH>              window size, e.g. 1360x1500 (default 1360x860)
//   --network                 open on the Network explorer tab instead of the Dashboard
//   --filter-class <0-5>      start with a predicted-class filter (see common/AttackClasses.h)
//   --filter-protocol <n>     start with a protocol filter (6 = TCP, 17 = UDP, 1 = ICMP)
//   --filter-time <HH:MM-HH:MM>  start with a time-window filter
//   --login-screenshot <file.png> [--create]
//                             save a picture of the sign-in (or create-account) window and quit

#include "auth/UserStore.h"
#include "gui/LoginDialog.h"
#include "gui/Logo.h"
#include "gui/MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QPalette>
#include <QStyleFactory>
#include <QTimer>

static void applyTheme(QApplication& app)
{
    app.setStyle(QStyleFactory::create("Fusion"));   // looks the same on Windows and Linux

    // Palette covers dialogs and anything the stylesheet does not reach.
    QPalette p;
    p.setColor(QPalette::Window, QColor("#111113"));
    p.setColor(QPalette::WindowText, QColor("#ececec"));
    p.setColor(QPalette::Base, QColor("#0f0f11"));
    p.setColor(QPalette::AlternateBase, QColor("#141416"));
    p.setColor(QPalette::Text, QColor("#ececec"));
    p.setColor(QPalette::Button, QColor("#1a1a1d"));
    p.setColor(QPalette::ButtonText, QColor("#ececec"));
    p.setColor(QPalette::Highlight, QColor("#e10600"));
    p.setColor(QPalette::HighlightedText, QColor("#ffffff"));
    p.setColor(QPalette::ToolTipBase, QColor("#141416"));
    p.setColor(QPalette::ToolTipText, QColor("#ececec"));
    p.setColor(QPalette::PlaceholderText, QColor("#8a8a92"));
    p.setColor(QPalette::Link, QColor("#ff3b2f"));
    app.setPalette(p);

    QFile qss(":/styles/theme.qss");
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
}

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("SecuroServ");
    QApplication::setOrganizationName("SecuroServ Team");
    applyTheme(app);
    app.setWindowIcon(QIcon(securoServLogo(256)));

    const QStringList args = app.arguments();

    // Accounts file (see UserStore.h). An optional demo account comes from environment
    // variables, never from the source code:
    //   SECUROSERV_DEMO_EMAIL     e.g. a @giki.edu.pk address
    //   SECUROSERV_DEMO_PASSWORD  must meet the password rules
    // It is only added when no accounts exist yet; otherwise use "Create an account".
    auth::UserStore store;
    if (!store.load()) {
        qWarning("Could not read %s", qPrintable(store.filePath()));
    }
    const QString demoEmail = qEnvironmentVariable("SECUROSERV_DEMO_EMAIL");
    const QString demoPassword = qEnvironmentVariable("SECUROSERV_DEMO_PASSWORD");
    if (!demoEmail.isEmpty() && !demoPassword.isEmpty() && !store.seedDemoAccount(demoEmail, demoPassword) &&
        store.count() == 0)
        qWarning("Demo account not created: check SECUROSERV_DEMO_EMAIL and SECUROSERV_DEMO_PASSWORD meet the rules");

    const int loginShot = args.indexOf("--login-screenshot");
    if (loginShot >= 0 && loginShot + 1 < args.size()) {
        auto* dlg = new LoginDialog(&store);
        if (args.contains("--create"))
            dlg->showCreateAccount();
        dlg->show();
        const QString path = args.at(loginShot + 1);
        QTimer::singleShot(600, dlg, [dlg, path] {
            dlg->grab().save(path);
            QApplication::quit();
        });
        const int rc = app.exec();
        delete dlg;
        return rc;
    }

    MainWindow window;
    window.resize(1360, 860);
    const int sizeArg = args.indexOf("--size");
    if (sizeArg >= 0 && sizeArg + 1 < args.size()) {
        const QStringList wh = args.at(sizeArg + 1).split('x');
        if (wh.size() == 2 && wh[0].toInt() > 0 && wh[1].toInt() > 0)
            window.resize(wh[0].toInt(), wh[1].toInt());
    }
    window.loadDemoData();

    auto signIn = [&store, &window]() -> bool {
        LoginDialog dlg(&store);
        if (dlg.exec() != QDialog::Accepted)
            return false;
        window.setSignedInUser(dlg.signedInName(), dlg.signedInEmail());
        return true;
    };

    const bool skipLogin = args.contains("--skip-login") || args.contains("--screenshot");
    if (!skipLogin && !signIn())
        return 0;   // closed the sign-in window
    window.show();
    const int csvArg = args.indexOf("--csv");
    if (csvArg >= 0 && csvArg + 1 < args.size())
        window.openCsvFile(args.at(csvArg + 1));

    QObject::connect(&window, &MainWindow::signOutRequested, &window, [&] {
        window.hide();
        window.setSignedInUser(QString(), QString());
        if (signIn())
            window.show();
        else
            QApplication::quit();
    });
    // Start-up filters and tab (for screenshots and demos)
    FlowFilter startFilter;
    auto intAfter = [&args](const QString& flag, int& out) {
        const int i = args.indexOf(flag);
        bool ok = false;
        if (i >= 0 && i + 1 < args.size()) {
            const int v = args.at(i + 1).toInt(&ok);
            if (ok) out = v;
        }
    };
    intAfter("--filter-class", startFilter.predictedClass);
    intAfter("--filter-protocol", startFilter.protocol);
    const int timeArg = args.indexOf("--filter-time");
    if (timeArg >= 0 && timeArg + 1 < args.size()) {
        const QStringList parts = args.at(timeArg + 1).split('-');
        if (parts.size() == 2) {
            startFilter.fromMinute = minuteOfDay(("x " + parts[0]).toStdString());
            startFilter.toMinute = minuteOfDay(("x " + parts[1]).toStdString());
        }
    }
    if (startFilter.isActive())
        window.setFilter(startFilter);
    if (args.contains("--network"))
        window.showNetworkExplorer();
    if (args.contains("--select-flagged"))
        window.selectFirstFlaggedEdge();

    const int shot = args.indexOf("--screenshot");
    if (shot >= 0 && shot + 1 < args.size()) {
        const QString path = args.at(shot + 1);
        QTimer::singleShot(800, &window, [&window, path] {
            window.grab().save(path);
            QApplication::quit();
        });
    }
    return app.exec();
}
