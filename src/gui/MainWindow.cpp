#include "gui/MainWindow.h"
#include "gui/Charts.h"
#include "gui/DashboardPage.h"
#include "gui/DemoData.h"
#include "gui/DetailsPanel.h"
#include "gui/FlowTable.h"
#include "gui/HeaderBar.h"
#include "gui/NetworkGraph.h"

#include "gui/ModelFile.h"
#include "common/BatchPredictor.h"
#include "common/FlowCsv.h"
#include "common/WebExport.h"
#include "common/Metrics.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <functional>
#include <memory>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <set>

namespace {
QString pct(double x) { return QString::number(x * 100.0, 'f', 1) + "%"; }

// "DoS Hulk (30)\nBENIGN (2)" (labels as written in the file) — one per line, most common first, at most 4 lines
QString countSummary(const std::map<QString, int>& counts)
{
    std::vector<std::pair<QString, int>> v(counts.begin(), counts.end());
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second > b.second; });
    QStringList parts;
    for (std::size_t i = 0; i < v.size() && i < 4; ++i)
        parts << QString("%1 (%2)").arg(v[i].first).arg(v[i].second);
    if (v.size() > 4)
        parts << QString("+ %1 more").arg(v.size() - 4);
    return parts.isEmpty() ? QString("–") : parts.join("\n");
}

QString name(int cls) { return QString::fromStdString(attack::className(cls)); }

const char* kRedMeaning =
    "Red means the model predicted an attack class (for example DoS_DDoS) for at least one flow here. "
    "It is not confirmation that the connection or host is malicious.";
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowTitle("SecuroServ — Network flow explorer");

    // ---- Menus ---------------------------------------------------------
    QMenu* file = menuBar()->addMenu("&File");
    QAction* openAct = file->addAction("&Open flow CSV…", this, &MainWindow::openCsv);
    openAct->setShortcut(QKeySequence::Open);
    file->addAction("Load &demo data", this, &MainWindow::loadDemoData);
    file->addAction("&Export results for the website…", this, &MainWindow::exportForWebsite);
    file->addSeparator();
    file->addAction("Sign &out", this, &MainWindow::signOutRequested);
    QAction* quitAct = file->addAction("&Quit", qApp, &QApplication::quit);
    quitAct->setShortcut(QKeySequence::Quit);

    QMenu* view = menuBar()->addMenu("&View");
    QMenu* tools = menuBar()->addMenu("&Tools");
    tools->addAction("Check rows and columns (csv_check)", this, &MainWindow::runCsvCheck);
    tools->addAction("Value types per column (datatype)", this, &MainWindow::runDatatype);
    tools->addAction("Clean for training (CleanData)…", this, &MainWindow::runCleanData);
    tools->addSeparator();
    tools->addAction("Run the tests", this, &MainWindow::runTests);
    QMenu* help = menuBar()->addMenu("&Help");
    help->addAction("Open project &website", this, &MainWindow::openWebsite);
    help->addAction("&About SecuroServ", this, &MainWindow::showAbout);

    // ---- Areas ---------------------------------------------------------
    m_header = new HeaderBar();
    m_dashboard = new DashboardPage();
    m_graph = new NetworkGraph();
    m_details = new DetailsPanel();
    m_table = new FlowTable();

    view->addAction("&Dashboard", this, &MainWindow::showDashboard)->setShortcut(QKeySequence("Ctrl+1"));
    view->addAction("&Network explorer", this, &MainWindow::showNetworkExplorer)->setShortcut(QKeySequence("Ctrl+2"));
    view->addSeparator();
    view->addAction("&Clear filters", this, [this] { setFilter(FlowFilter()); })->setShortcut(QKeySequence("Ctrl+Shift+X"));
    view->addAction("&Reset graph view", m_graph, &NetworkGraph::resetView)->setShortcut(QKeySequence("Ctrl+0"));

    // Filter bar, shared by both tabs
    auto* filterBar = new QFrame();
    filterBar->setObjectName("FilterBar");
    auto* filterCaption = new QLabel("Filters");
    filterCaption->setObjectName("FilterCaption");
    m_filterText = new QLabel();
    m_filterText->setObjectName("FilterText");
    m_attacksOnly = new QCheckBox("Predicted attacks only");
    m_clearFilters = new QPushButton("Clear filters");
    auto* fb = new QHBoxLayout(filterBar);
    fb->setContentsMargins(20, 8, 20, 8);
    fb->setSpacing(12);
    fb->addWidget(filterCaption);
    fb->addWidget(m_filterText, 1);
    fb->addWidget(m_attacksOnly);
    fb->addWidget(m_clearFilters);

    // Graph panel: header (protocol menu, labels, reset), view, legend
    auto* graphPanel = new QFrame();
    graphPanel->setObjectName("Panel");
    auto* graphTitle = new QLabel("Network topology");
    graphTitle->setObjectName("PanelTitle");
    auto* graphHint = new QLabel("Scroll to zoom · drag to pan · click a node or edge");
    graphHint->setObjectName("Muted");
    m_graphNote = new QLabel();
    m_graphNote->setObjectName("ScopeLabel");
    m_protocolBox = new QComboBox();
    m_protocolBox->setObjectName("protocolBox");
    m_protocolBox->setToolTip("Show only connections over one protocol");
    m_protocolBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_protocolLabels = new QCheckBox("Protocol labels");
    m_protocolLabels->setToolTip("Write the protocol on every connection (hover or click one to see its protocol)");
    auto* resetBtn = new QPushButton("Reset view");
    connect(resetBtn, &QPushButton::clicked, m_graph, &NetworkGraph::resetView);
    auto* graphBar = new QHBoxLayout();
    graphBar->addWidget(graphTitle);
    graphBar->addSpacing(10);
    graphBar->addWidget(graphHint);
    graphBar->addSpacing(10);
    graphBar->addWidget(m_graphNote);
    graphBar->addStretch();
    graphBar->addWidget(m_protocolBox);
    graphBar->addWidget(m_protocolLabels);
    graphBar->addWidget(resetBtn);

    auto* legend = new QLabel(
        "<span style='color:#e10600;font-weight:700'>━━</span>&nbsp; predicted attack "
        "(not confirmed malicious) &nbsp;&nbsp;"
        "<span style='color:#5a5a62;font-weight:700'>━━</span>&nbsp; predicted benign &nbsp;&nbsp;│&nbsp;&nbsp; "
        "Line style = protocol: <b>━━</b> TCP &nbsp;<b>╍╍</b> UDP &nbsp;<b>┈┈</b> ICMP &nbsp;<b>─·─</b> other "
        "&nbsp;&nbsp;│&nbsp;&nbsp; Width = flows · Node size = flows involving the endpoint");
    legend->setObjectName("Legend");
    legend->setWordWrap(true);

    auto* graphLayout = new QVBoxLayout(graphPanel);
    graphLayout->setContentsMargins(14, 12, 14, 10);
    graphLayout->setSpacing(8);
    graphLayout->addLayout(graphBar);
    graphLayout->addWidget(m_graph, 1);
    graphLayout->addWidget(legend);

    auto* top = new QSplitter(Qt::Horizontal);
    top->addWidget(graphPanel);
    top->addWidget(m_details);
    top->setStretchFactor(0, 3);
    top->setStretchFactor(1, 1);
    top->setSizes({900, 340});
    top->setChildrenCollapsible(false);

    auto* split = new QSplitter(Qt::Vertical);
    split->addWidget(top);
    split->addWidget(m_table);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    split->setSizes({540, 250});
    split->setChildrenCollapsible(false);

    auto* explorer = new QWidget();
    auto* explorerLayout = new QVBoxLayout(explorer);
    explorerLayout->setContentsMargins(12, 12, 12, 8);
    explorerLayout->addWidget(split);

    auto* dashScroll = new QScrollArea();
    dashScroll->setObjectName("DashScroll");
    dashScroll->setWidgetResizable(true);
    dashScroll->setFrameShape(QFrame::NoFrame);
    auto* dashHolder = new QWidget();
    dashHolder->setObjectName("DashHolder");
    auto* dashLayout = new QVBoxLayout(dashHolder);
    dashLayout->setContentsMargins(12, 12, 12, 12);
    dashLayout->addWidget(m_dashboard);
    dashScroll->setWidget(dashHolder);

    m_tabs = new QTabWidget();
    m_tabs->setObjectName("MainTabs");
    m_tabs->setDocumentMode(true);
    m_tabs->tabBar()->setDrawBase(false);
    m_tabs->addTab(dashScroll, "Dashboard");
    m_tabs->addTab(explorer, "Network explorer");

    auto* central = new QWidget();
    central->setObjectName("Central");
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_header);
    layout->addWidget(filterBar);
    layout->addWidget(m_tabs, 1);
    setCentralWidget(central);

    statusBar()->showMessage("Educational prototype · not a production intrusion-detection system");
    m_userLabel = new QLabel();
    m_userLabel->setObjectName("Muted");
    statusBar()->addPermanentWidget(m_userLabel);

    // ---- Wiring --------------------------------------------------------
    connect(m_graph, &NetworkGraph::nodeClicked, this, &MainWindow::showNodeDetails);
    connect(m_graph, &NetworkGraph::edgeClicked, this, &MainWindow::showEdgeDetails);
    connect(m_graph, &NetworkGraph::selectionCleared, this, &MainWindow::showOverview);
    connect(m_table, &FlowTable::scopeCleared, this, [this] { m_graph->scene()->clearSelection(); });
    connect(m_protocolLabels, &QCheckBox::toggled, m_graph, &NetworkGraph::setShowProtocolLabels);

    connect(m_clearFilters, &QPushButton::clicked, this, [this] { setFilter(FlowFilter()); });
    connect(m_attacksOnly, &QCheckBox::toggled, this, [this](bool on) {
        FlowFilter f = m_filter;
        if (on) f.predictedClass = FlowFilter::kAnyAttack;
        else if (f.predictedClass == FlowFilter::kAnyAttack) f.predictedClass = FlowFilter::kAny;
        setFilter(f);
    });
    connect(m_protocolBox, &QComboBox::activated, this, [this](int index) {
        FlowFilter f = m_filter;
        f.protocol = m_protocolBox->itemData(index).toInt();
        setFilter(f);
    });

    // Dashboard clicks: clicking the selected item again removes that part of the filter.
    connect(m_dashboard, &DashboardPage::predictedClassClicked, this, [this](int cls) {
        FlowFilter f = m_filter;
        f.predictedClass = f.predictedClass == cls ? FlowFilter::kAny : cls;
        setFilter(f);
    });
    connect(m_dashboard, &DashboardPage::protocolClicked, this, [this](int proto) {
        FlowFilter f = m_filter;
        f.protocol = f.protocol == proto ? FlowFilter::kAny : proto;
        setFilter(f);
    });
    connect(m_dashboard, &DashboardPage::timeRangeSelected, this, [this](int from, int to) {
        FlowFilter f = m_filter;
        f.fromMinute = from;
        f.toMinute = to;
        setFilter(f);
    });
    connect(m_dashboard, &DashboardPage::timeRangeCleared, this, [this] { setFilter(m_filter.withoutTime()); });
    connect(m_dashboard, &DashboardPage::cellClicked, this, [this](int actual, int predicted) {
        FlowFilter f = m_filter;
        const bool same = f.actualClass == actual && f.predictedClass == predicted;
        f.actualClass = same ? FlowFilter::kAny : actual;
        f.predictedClass = same ? FlowFilter::kAny : predicted;
        setFilter(f);
        if (!same)
            showNetworkExplorer();   // the flows are listed in the table there
    });
    connect(m_dashboard, &DashboardPage::endpointClicked, this, [this](const QString& ip) {
        showNetworkExplorer();
        if (m_graph->selectNode(ip))
            return;
        for (int i = 0; i < int(m_graphData.nodes.size()); ++i)   // not drawn: still show its details
            if (m_graphData.nodes[std::size_t(i)].ipAddress == ip.toStdString())
                showNodeDetails(i);
    });
}

void MainWindow::setSignedInUser(const QString& name, const QString& email)
{
    m_userLabel->setText(email.isEmpty() ? QString()
                                         : QString("Signed in as %1 (%2)  ").arg(name.toHtmlEscaped(), email));
}

void MainWindow::showDashboard() { m_tabs->setCurrentIndex(0); }
void MainWindow::showNetworkExplorer() { m_tabs->setCurrentIndex(1); }

void MainWindow::loadDemoData()
{
    auto flows = demo::makeFlows();
    auto predictions = demo::makePredictions(flows);
    m_demo = true;
    m_csvPath.clear();
    m_sourceName = "Demo data (made-up flows, simulated predictions)";
    setData(std::move(flows), std::move(predictions), demo::makeModelInfo(),
            "Demo data · made-up flows for Wednesday 5 July 2017 in CIC-IDS2017 style · six-class model output simulated");
}

namespace {

// The project folder (the one with web/login.html), found by looking upwards from the folder
// the .exe is in: build/SecuroServ.exe -> the project folder. Empty if not found.
QString projectFolder()
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (int up = 0; up < 6; ++up) {
        if (QFileInfo::exists(dir.filePath("web/login.html")))
            return dir.absolutePath();
        if (!dir.cdUp())
            break;
    }
    return QString();
}

} // namespace

void MainWindow::exportForWebsite()
{
    if (m_flows.empty() || m_csvPath.isEmpty()) {   // the demo data is made up; the website has its own sample
        QMessageBox::information(this, "Nothing to export", "Open a CSV first (File › Open flow CSV…).");
        return;
    }
    const QString project = projectFolder();
    const QString suggested = project.isEmpty() ? QDir::home().filePath("real_data.js") : project + "/web/real_data.js";
    const QString path = QFileDialog::getSaveFileName(this, "Save results for the website (web/real_data.js)",
                                                      suggested, "JavaScript (*.js)");
    if (path.isEmpty())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const WebExportResult r = writeWebData(QFile::encodeName(path).toStdString(), m_flows, m_predictions,
                                           m_sourceName.toStdString());
    QApplication::restoreOverrideCursor();
    if (!r.error.empty()) {
        QMessageBox::warning(this, "Export failed", QString::fromStdString(r.error));
        return;
    }
    QString note = QString("Saved %1 flows (of %2) with the model's predictions to\n%3")
                       .arg(QLocale().toString(qulonglong(r.written)), QLocale().toString(qulonglong(m_flows.size())),
                            QDir::toNativeSeparators(path));
    if (r.skipped)
        note += QString("\n(%1 flows with a protocol other than TCP, UDP or ICMP were left out.)").arg(r.skipped);
    if (QFileInfo(path).fileName() != "real_data.js" || !QFileInfo::exists(QFileInfo(path).dir().filePath("login.html")))
        note += "\n\nThe website only reads it as real_data.js in its web folder, so copy it there."
                "\nOpen the website now?";
    else
        note += "\n\nThe website's pages now show these results (delete the file to go back to the sample)."
                "\nOpen the website now?";
    if (QMessageBox::question(this, "Exported for the website", note) == QMessageBox::Yes)
        openWebsite();
}

void MainWindow::openWebsite()
{
    const QString project = projectFolder();
    if (project.isEmpty()) {
        QMessageBox::information(this, "Website not found",
            "Could not find the project's web folder next to the app.\n"
            "Open web/login.html from the project folder in your browser.");
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(project + "/web/login.html"));
}

QString MainWindow::csvForTool()
{
    if (!m_csvPath.isEmpty())
        return m_csvPath;
    return QFileDialog::getOpenFileName(this, "Choose a CIC-IDS2017 flow CSV", QString(),
                                        "CSV files (*.csv);;All files (*)");
}

void MainWindow::runCsvCheck()
{
    const QString csv = csvForTool();
    if (!csv.isEmpty())
        runPrograms("csv_check: rows and columns of " + QFileInfo(csv).fileName(), {{"csv_check", csv}});
}

void MainWindow::runDatatype()
{
    const QString csv = csvForTool();
    if (!csv.isEmpty())
        runPrograms("datatype: value types in " + QFileInfo(csv).fileName(), {{"datatype", csv}});
}

void MainWindow::runCleanData()
{
    const QString csv = csvForTool();
    if (csv.isEmpty())
        return;
    const QFileInfo in(csv);
    const QString out = QFileDialog::getSaveFileName(this, "Save the cleaned file (train.csv layout)",
                                                     in.dir().filePath(in.completeBaseName() + "_clean.csv"),
                                                     "CSV files (*.csv)");
    if (!out.isEmpty())
        runPrograms("CleanData: " + in.fileName(), {{"clean_data", csv, out}});
}

void MainWindow::runTests()
{
    runPrograms("Tests", {{"test_auth"}, {"test_flowfilter"}, {"test_metrics"}, {"test_treemodel"}});
}

void MainWindow::runPrograms(const QString& title, const QList<QStringList>& commands)
{
    // The programs are built into the same folder as the app (see CMakeLists.txt).
    const QString here = QCoreApplication::applicationDirPath();
    for (const QStringList& c : commands) {
        if (QStandardPaths::findExecutable(c.first(), {here}).isEmpty()) {
            QMessageBox::information(this, "Program not built",
                QString("%1 is not in %2.\n\nBuild the project again: CMake builds the data tools and the "
                        "tests together with the app.").arg(c.first(), QDir::toNativeSeparators(here)));
            return;
        }
    }

    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);
    dialog->resize(820, 560);
    auto* output = new QPlainTextEdit(dialog);
    output->setReadOnly(true);
    output->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    auto* close = new QPushButton("Close", dialog);
    connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    auto* layout = new QVBoxLayout(dialog);
    layout->addWidget(output);
    layout->addWidget(close, 0, Qt::AlignRight);

    auto* process = new QProcess(dialog);   // closing the window stops a program that is still running
    process->setProcessChannelMode(QProcess::MergedChannels);
    process->setWorkingDirectory(QDir::tempPath());   // test_treemodel writes a small file there
    auto queue = std::make_shared<QList<QStringList>>(commands);
    auto startNext = std::make_shared<std::function<void()>>();
    *startNext = [process, output, queue, here] {
        if (queue->isEmpty()) {
            output->appendPlainText("\nAll done.");
            return;
        }
        const QStringList c = queue->takeFirst();
        output->appendPlainText("> " + c.join(' ') + "\n");
        process->start(QStandardPaths::findExecutable(c.first(), {here}), c.mid(1));
    };
    connect(process, &QProcess::readyRead, output, [process, output] {
        output->moveCursor(QTextCursor::End);
        output->insertPlainText(QString::fromLocal8Bit(process->readAll()));
        output->moveCursor(QTextCursor::End);
    });
    connect(process, &QProcess::finished, output, [output, startNext](int code, QProcess::ExitStatus status) {
        output->appendPlainText(status == QProcess::NormalExit ? QString("[finished, exit code %1]\n").arg(code)
                                                               : QString("[stopped]\n"));
        (*startNext)();
    });
    connect(process, &QProcess::errorOccurred, output, [output](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            output->appendPlainText("[could not start the program]");
    });
    dialog->show();
    (*startNext)();
}

void MainWindow::openCsv()
{
    const QString path = QFileDialog::getOpenFileName(this, "Open a CIC-IDS2017 flow CSV", QString(),
                                                      "CSV files (*.csv);;All files (*)");
    if (!path.isEmpty())
        openCsvFile(path);
}

bool MainWindow::openCsvFile(const QString& path)
{
    // 1. The trained model, built into the app from ml/model_100_rounds.json (see resources.qrc).
    if (m_trainedModel.empty()) {
        QString error;
        if (!loadModelFile(":/model.json", m_trainedModel, m_trainedInfo, error)) {
            QMessageBox::warning(this, "Model not available", error);
            return false;
        }
    }

    // 2. Read the file; each flow is predicted on background threads while reading goes on.
    QProgressDialog progress(QString("Reading %1 and running the model…").arg(QFileInfo(path).fileName()),
                             "Cancel", 0, 100, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);
    QElapsedTimer clock;
    clock.start();
    BatchPredictor predictor(m_trainedModel);
    FlowCsvResult result = readFlowCsv(
        QFile::encodeName(path).toStdString(), m_trainedModel.featureNames,
        [&predictor](const float* features) { predictor.add(features); },
        [&progress](double share) {
            progress.setValue(int(share * 99));
            QCoreApplication::processEvents();
            return !progress.wasCanceled();
        });
    const std::vector<double> probabilities = predictor.finish();
    progress.setValue(100);
    if (!result.error.empty()) {
        if (result.error != "Cancelled")
            QMessageBox::warning(this, "Cannot use this file", QString::fromStdString(result.error));
        return false;
    }
    if (result.flows.empty()) {
        QMessageBox::warning(this, "No flows", "The file has a header but no flow rows the app could read.");
        return false;
    }

    // 3. One Prediction per flow: the six probabilities, and the most likely class.
    std::vector<Prediction> predictions(result.flows.size());
    for (std::size_t i = 0; i < predictions.size(); ++i) {
        predictions[i].flowId = i;
        for (int c = 0; c < attack::kClassCount; ++c)
            predictions[i].probabilities[std::size_t(c)] = probabilities[i * attack::kClassCount + std::size_t(c)];
        predictions[i].pickClass();
    }
    const std::size_t flowCount = result.flows.size();
    m_demo = false;
    m_csvPath = path;
    m_sourceName = QFileInfo(path).fileName();
    setData(std::move(result.flows), std::move(predictions), m_trainedInfo,
            QString("%1 · %2 flows · predictions by the trained XGBoost model (ml/model_100_rounds.json)")
                .arg(QFileInfo(path).fileName(), QLocale().toString(qulonglong(flowCount))));
    statusBar()->showMessage(QString("Loaded %1 flows in %2 s%3")
                                 .arg(QLocale().toString(qulonglong(flowCount)))
                                 .arg(clock.elapsed() / 1000.0, 0, 'f', 1)
                                 .arg(result.skippedRows ? QString(" · skipped %1 rows with missing values or the wrong "
                                                                   "number of columns").arg(result.skippedRows)
                                                         : QString()));
    return true;
}

void MainWindow::setData(std::vector<FlowRecord> flows, std::vector<Prediction> predictions,
                         ModelInfo model, const QString& sourceDescription)
{
    m_flows = std::move(flows);
    m_predictions = std::move(predictions);
    m_model = std::move(model);
    m_filter = FlowFilter();
    prepareFlows(m_flows);   // minute and label class, once

    // The views look flows and predictions up by id, so id must equal the position in the vector,
    // and every flow needs a prediction. If the counts differ, keep only the flows that have one
    // (instead of reading past the end of the predictions later).
    if (m_predictions.size() != m_flows.size()) {
        qWarning("setData: %zu flows but %zu predictions; keeping %zu", m_flows.size(), m_predictions.size(),
                 std::min(m_flows.size(), m_predictions.size()));
        const std::size_t keep = std::min(m_flows.size(), m_predictions.size());
        m_flows.resize(keep);
        m_predictions.resize(keep);
    }
    for (std::size_t i = 0; i < m_flows.size(); ++i) {
        if (m_flows[i].id != i)
            m_flows[i].id = i;
        if (i < m_predictions.size())
            m_predictions[i].flowId = i;
    }

    // Protocol menu: every protocol in the data, most flows first.
    std::map<int, int> protoCount;
    for (const FlowRecord& f : m_flows)
        protoCount[f.protocol]++;
    std::vector<std::pair<int, int>> protos(protoCount.begin(), protoCount.end());
    std::sort(protos.begin(), protos.end(), [](auto& a, auto& b) { return a.second > b.second; });
    m_protocolBox->clear();
    m_protocolBox->addItem("All protocols", FlowFilter::kAny);
    for (const auto& [proto, n] : protos)
        m_protocolBox->addItem(QString("%1 (%2 flows)").arg(QString::fromStdString(protocolName(proto))).arg(n), proto);

    m_header->setSource(sourceDescription);
    m_table->setFlows(m_flows, m_predictions);
    m_dashboard->setData(&m_flows, &m_predictions);
    applyFilter();
}

void MainWindow::setFilter(const FlowFilter& filter)
{
    m_filter = filter;
    applyFilter();
}

void MainWindow::applyFilter()
{
    m_visible.clear();
    std::set<int> protocols;
    int predictedAttacks = 0;
    for (const FlowRecord& f : m_flows) {
        if (f.id >= m_predictions.size() || !m_filter.matches(f, m_predictions[f.id]))
            continue;
        m_visible.push_back(f.id);
        protocols.insert(f.protocol);
        if (m_predictions[f.id].isAttack())
            ++predictedAttacks;
    }

    // The graph only shows endpoints and connections that still have flows.
    // (With the real flow processor, call buildNetworkGraph(m_flows, m_predictions, m_visible) here.)
    m_graphData = demo::buildGraph(m_flows, m_predictions, m_visible);

    m_header->setStats(int(m_graphData.nodes.size()), int(m_visible.size()), int(protocols.size()), predictedAttacks);
    m_graph->setGraph(m_graphData);
    m_graphNote->setText(m_graph->hiddenNodeCount()
        ? QString("%1 busiest of %2 endpoints shown").arg(NetworkGraph::kMaxNodes).arg(QLocale().toString(qulonglong(m_graphData.nodes.size())))
        : QString());
    m_table->setBaseIds(m_visible, m_filter.isActive() ? QString("Filtered flows") : QString("All flows"));
    m_dashboard->refresh(m_filter);
    syncFilterControls();
    showOverview();
}

void MainWindow::syncFilterControls()
{
    const QString text = QString::fromStdString(m_filter.describe());
    m_filterText->setText(text.isEmpty() ? "None — click a chart on the dashboard, or pick a protocol above the graph"
                                         : text);
    m_filterText->setProperty("active", m_filter.isActive());
    m_filterText->style()->unpolish(m_filterText);
    m_filterText->style()->polish(m_filterText);
    m_clearFilters->setEnabled(m_filter.isActive());

    const QSignalBlocker b1(m_attacksOnly);
    m_attacksOnly->setChecked(m_filter.predictedClass == FlowFilter::kAnyAttack);
    const QSignalBlocker b2(m_protocolBox);
    const int i = m_protocolBox->findData(m_filter.protocol);
    m_protocolBox->setCurrentIndex(i >= 0 ? i : 0);
}

void MainWindow::showOverview()
{
    m_table->clearScope();

    Confusion conf;
    for (std::size_t id : m_visible)
        conf.add(m_flows[id].labelClass, m_predictions[id].predictedClass);

    QStringList recall;
    for (int c = 0; c < attack::kClassCount; ++c)
        if (conf.support(c) > 0)
            recall << QString("%1 %2").arg(shortClassName(c), pct(conf.recall(c)));
    QString classNames;   // two names per line so the text fits the panel
    for (int c = 0; c < attack::kClassCount; ++c) {
        if (c > 0)
            classNames += (c % 2 == 0) ? ",\n" : ", ";
        classNames += shortClassName(c);
    }
    QStringList top;
    for (std::size_t i = 0; i < m_model.featureImportance.size() && i < 3; ++i)
        top << QString("%1 (%2)").arg(QString::fromStdString(m_model.featureImportance[i].first),
                                      QString::number(m_model.featureImportance[i].second * 100, 'f', 0) + "%");

    DetailsPanel::Rows rows = {
        {"Classifier", QString::fromStdString(m_model.name)},
        {"Output", "One probability per class;\nthe highest one wins"},
        {"Classes", classNames},
        {"Trees", QString("%1 rounds × %2 classes\n= %3 trees, depth %4")
                      .arg(m_model.rounds).arg(m_model.classCount).arg(m_model.treeCount()).arg(m_model.maxDepth)},
        {"Learning rate", QString::number(m_model.learningRate, 'g', 3)},
        {m_filter.isActive() ? "Accuracy (shown flows)" : "Accuracy", conf.total ? pct(conf.accuracy()) : "–"},
        {m_filter.isActive() ? "Macro F1 (shown flows)" : "Macro F1", conf.total ? QString::number(conf.macroF1(), 'f', 3) : "–"},
        {m_filter.isActive() ? "Recall (shown flows)" : "Recall by class", recall.isEmpty() ? "–" : recall.join("\n")},
        {"False alarms", QString::number(conf.falseAlarms())},
        {"Missed attacks", QString::number(conf.missedAttacks())},
        {"Wrong attack type", QString::number(conf.wrongAttackType())},
        {"Top features", top.isEmpty() ? "–" : top.join("\n")},
    };
    QString note = m_demo
        ? "Demo data: predictions are simulated. Open a CIC-IDS2017 CSV (File › Open) to see the trained "
          "model's real predictions. Click a node or edge to inspect it."
        : "Predictions come from the trained model (ml/model_100_rounds.json). Scores compare them with the "
          "CSV's labels, grouped into the six classes. Click a node or edge to inspect it.";
    if (conf.unknownLabel)
        note += QString(" %1 flows have labels the model was not trained on and are left out of the scores.")
                    .arg(conf.unknownLabel);
    m_details->setDetails("Model overview", m_filter.isActive() ? "Filtered flows" : "Nothing selected",
                          QString("%1 flows shown").arg(QLocale().toString(qulonglong(m_visible.size()))), rows, note, false);
}

MainWindow::Summary MainWindow::summarise(const std::vector<std::size_t>& ids) const
{
    Summary s;
    for (std::size_t id : ids) {
        const FlowRecord& f = m_flows[id];
        const Prediction& p = m_predictions[id];
        s.protocols[QString::fromStdString(protocolName(f.protocol))]++;
        s.labels[QString::fromStdString(f.originalLabel)]++;
        s.predicted[name(p.predictedClass)]++;
        s.packets += f.totalFwdPackets + f.totalBackwardPackets;
        s.confidenceSum += p.confidence();
        s.highestAttack = std::max(s.highestAttack, p.attackProbability());
    }
    return s;
}

void MainWindow::showNodeDetails(int nodeIndex)
{
    if (nodeIndex < 0 || nodeIndex >= int(m_graphData.nodes.size()))
        return;
    const NodeData& node = m_graphData.nodes[std::size_t(nodeIndex)];
    const std::string& ip = node.ipAddress;

    std::vector<std::size_t> ids;
    int connections = 0;
    for (const EdgeSummary& e : m_graphData.edges)
        if (e.endpointA == ip || e.endpointB == ip) {
            ++connections;
            ids.insert(ids.end(), e.flowIds.begin(), e.flowIds.end());
        }
    std::sort(ids.begin(), ids.end());
    int asSource = 0;
    std::map<QString, int> portsIn;
    for (std::size_t id : ids) {
        if (m_flows[id].sourceIP == ip) ++asSource;
        else portsIn[QString::number(m_flows[id].destinationPort)]++;
    }
    const Summary s = summarise(ids);

    DetailsPanel::Rows rows = {
        {"Flows involving", QString::number(node.flowCount)},
        {"Predicted attack", QString("%1 of %2").arg(node.flaggedFlows).arg(node.flowCount)},
        {"Predicted classes", countSummary(s.predicted)},
        {"Highest P(attack)", pct(s.highestAttack)},
        {"Connected to", QString("%1 endpoint%2").arg(connections).arg(connections == 1 ? "" : "s")},
        {"Connected over", countSummary(s.protocols)},
        {"As source / dest.", QString("%1 / %2").arg(asSource).arg(int(ids.size()) - asSource)},
        {"Ports received on", countSummary(portsIn)},
        {"Dataset labels", countSummary(s.labels)},
    };
    const bool flagged = node.flaggedFlows > 0;
    m_details->setDetails("Selected endpoint", QString::fromStdString(ip),
                          "An IP address in the data, not necessarily one physical device.",
                          rows, flagged ? kRedMeaning : QString(), flagged);
    m_table->setScope(QString("Flows involving %1").arg(QString::fromStdString(ip)), ids);
}

void MainWindow::showEdgeDetails(int edgeIndex)
{
    if (edgeIndex < 0 || edgeIndex >= int(m_graphData.edges.size()))
        return;
    const EdgeSummary& e = m_graphData.edges[std::size_t(edgeIndex)];
    const Summary s = summarise(e.flowIds);
    std::map<QString, int> ports;
    for (std::size_t id : e.flowIds)
        ports[QString::number(m_flows[id].destinationPort)]++;
    const QString a = QString::fromStdString(e.endpointA);
    const QString b = QString::fromStdString(e.endpointB);

    DetailsPanel::Rows rows = {
        {"Connected over", countSummary(s.protocols)},
        {"Flows", QString::number(e.flowCount)},
        {"Predicted attack", QString("%1 of %2").arg(e.predictedAttackFlows).arg(e.flowCount)},
        {"Predicted classes", countSummary(s.predicted)},
        {"Average confidence", pct(e.flowIds.empty() ? 0.0 : s.confidenceSum / double(e.flowIds.size()))},
        {QString("%1 → %2").arg(a, b), QString::number(e.flowsAtoB)},
        {QString("%1 → %2").arg(b, a), QString::number(e.flowsBtoA)},
        {"Destination ports", countSummary(ports)},
        {"Packets (total)", QLocale().toString(qlonglong(s.packets))},
        {"Dataset labels", countSummary(s.labels)},
    };
    const bool flagged = e.predictedAttackFlows > 0;
    m_details->setDetails("Selected connection", QString("%1\n↔ %2").arg(a, b),
                          "Summary of every flow between these two endpoints, both directions.",
                          rows, flagged ? kRedMeaning : QString(), flagged);
    m_table->setScope(QString("Flows between %1 and %2").arg(a, b), e.flowIds);
}

void MainWindow::selectFirstFlaggedEdge()
{
    int best = -1;
    for (int i = 0; i < int(m_graphData.edges.size()); ++i)
        if (m_graphData.edges[i].predictedAttackFlows > 0 &&
            (best < 0 || m_graphData.edges[i].flowCount > m_graphData.edges[best].flowCount))
            best = i;
    if (best >= 0) {
        showNetworkExplorer();
        m_graph->selectEdge(best);
    }
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, "About SecuroServ",
        "<b>SecuroServ</b> — network flow explorer (prototype)<br><br>"
        "Reads recorded network-flow CSV data, draws which IP endpoints talk to each other and over "
        "which protocol, and shows which attack type the team's trained gradient-boosting model (XGBoost, "
        "six classes: BENIGN, DoS_DDoS, PortScan, BruteForce, WebAttack, Bot) predicts for each flow. "
        "Open a CIC-IDS2017 CSV with File › Open; the model runs inside the app.<br><br>"
        "Educational prototype for a semester project. It is not a production intrusion-detection "
        "system, and a red connection is not proof that a host is compromised.<br><br>"
        "C++17 · Qt 6 Widgets · CMake");
}
