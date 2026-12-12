#include "main_window.hpp"
#include "trace_window.hpp"
#include "process_peer.hpp"
#include <QFile>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QTemporaryDir>
#include <QProcess>
#include <QJsonDocument>
#include <QtTest>
using namespace smartelevator;
class ReportOpener : public QObject {
    Q_OBJECT
public:
    QUrl opened;
    ReportOpener(){QDesktopServices::setUrlHandler("file",this,"record");}
    ~ReportOpener(){QDesktopServices::unsetUrlHandler("file");}
public slots:
    void record(const QUrl& url){opened=url;}
};
class RemoteGuiTests : public QObject {
    Q_OBJECT
    QTemporaryDir directory;
    QString fixture;
    void configure(MainWindow &w) {
        w.findChild<QLineEdit *>("configPath")->setText(fixture);
        w.findChild<QComboBox *>("allocationPolicy")->setCurrentIndex(3);
        w.findChild<QSpinBox *>("remotePort")->setValue(0);
        w.findChild<QSpinBox *>("requestCount")->setValue(1);
        w.findChild<QLineEdit *>("horizonSeconds")->setText("0");
    }
  private slots:
    void initTestCase() {
        fixture = directory.filePath("remote.json");
        QFile file(fixture);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            R"({"seed":73129,"building":{"name":"Qt remote fixture","floors":{"min":0,"max":1},"elevators":[{"id":"A","floors":{"min":0,"max":1},"initial_floor":0,"max_weight_kg":500,"max_persons":5,"door_open_s":0.001,"door_close_s":0.001,"max_speed_floors_per_s":100,"acceleration_floors_per_s2":10000,"boarding_time_s":{"mean":0.002,"std":0,"min":0}}]}})");
    }
    void pauseStepResumeAndResponsiveness() {
        MainWindow w;
        w.show();
        configure(w);
        QVERIFY(!w.findChild<QComboBox *>("playbackSpeed")->isEnabled());
        w.findChild<QPushButton *>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0) && w.latest(0)->remote_port, 3000);
        QVERIFY(w.latest(0)->remote);
        QVERIFY(!w.latest(1));
        QVERIFY(!w.latest(0)->last_assignment);
        QCOMPARE(w.findChild<QComboBox *>("playbackSpeed")->currentText(),QString("1x"));
        ProcessPeer peer(TEST_PEER_PATH, w.latest(0)->remote_port, "blocked");
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->allocation_status == "Pending remote ETD response", 3000);
        int beats = 0;
        QTimer heartbeat;
        connect(&heartbeat, &QTimer::timeout, this, [&] { ++beats; });
        heartbeat.start(10);
        w.findChild<QPushButton *>("pauseButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->pause_pending, 1000);
        QVERIFY(!w.latest(0)->paused);
        QTRY_VERIFY_WITH_TIMEOUT(beats > 5, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->paused && !w.latest(0)->pause_pending, 5000);
        QVERIFY(!w.latest(0)->terminal);
        const double frozen = w.latest(0)->virtual_time_s;
        // Secondary live liveness check, not the deterministic timing oracle:
        // stay paused beyond the unchanged five-second peer receive deadline.
        QTest::qWait(5200);
        QVERIFY(!w.latest(0)->terminal);
        QCOMPARE(w.latest(0)->virtual_time_s, frozen);
        const auto sequence = w.latest(0)->sequence;
        w.findChild<QPushButton *>("stepButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(
            w.latest(0)->paused && !w.latest(0)->pause_pending && w.latest(0)->sequence > sequence, 3000);
        w.findChild<QPushButton *>("resumeButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->terminal, 5000);
        QCOMPARE(w.latest(0)->status, std::string("Completed"));
        QVERIFY(w.completedResult(0));
        QCOMPARE(w.latest(0)->evaluation.completed, std::size_t(1));
        QVERIFY(w.latest(0)->evaluation.total_s);
        QVERIFY(w.latest(0)->last_assignment);
        QCOMPARE(w.latest(0)->last_assignment->elevator_id,std::string("A"));
        const auto* etdPane=w.findChild<QGraphicsView*>("etdBuilding")->parentWidget();
        QVERIFY(etdPane->findChild<QLabel*>("decision")->text().contains("Latest remote decision"));
        const QString directory=qEnvironmentVariable("SMART_ELEVATOR_SCREENSHOT_DIR");
        if(!directory.isEmpty()){
            QVERIFY(QDir().mkpath(directory));
            QVERIFY(w.grab().save(QDir(directory).filePath("loopback-completed.png")));
        }
        QCOMPARE(peer.wait(), 0);
    }
    void lanSelectionAndInvalidAddress() {
        MainWindow w;
        auto* policy = w.findChild<QComboBox*>("allocationPolicy");
        auto* address = w.findChild<QLineEdit*>("privateBindAddress");
        auto* start = w.findChild<QPushButton*>("startButton");
        QCOMPARE(policy->currentIndex(), 2);
        configure(w);
        QVERIFY(!address->isEnabled());
        policy->setCurrentIndex(remoteLanSelection);
        QVERIFY(address->isEnabled());
        QVERIFY(!w.findChild<QComboBox*>("playbackSpeed")->isEnabled());
        address->setText("0.0.0.0");
        start->click();
        QTRY_VERIFY(w.findChild<QLabel*>("runStatus")->text().contains("private IPv4"));
        QVERIFY(!w.latest(0) && !w.latest(1));
        auto* failedTrace=w.findChild<TraceWindow*>();
        QVERIFY(failedTrace);
        QTRY_VERIFY_WITH_TIMEOUT(!failedTrace->reportPath().isEmpty(),3000);
        QVERIFY(start->isEnabled());
        QFile summaryFile(QFileInfo(failedTrace->reportPath()).dir().filePath("summary.json"));
        QVERIFY(summaryFile.open(QIODevice::ReadOnly));
        const auto summary=QJsonDocument::fromJson(summaryFile.readAll()).object();
        QVERIFY(summary["run_status"].toString().startsWith("Error"));
        QVERIFY(summary["pc_round_trips"].toArray().isEmpty());
        policy->setCurrentIndex(remoteLoopbackSelection);
        QVERIFY(!address->isEnabled());
    }
    void cliOptionsAndCompleteRun_data() {
        QTest::addColumn<bool>("lan");
        QTest::addColumn<bool>("outputFirst");
        QTest::addColumn<bool>("existingFile");
        QTest::newRow("legacy loopback export") << false << true << false;
        QTest::newRow("private bind before export") << true << false << false;
        QTest::newRow("export before private bind") << true << true << false;
        QTest::newRow("refused loopback export") << false << true << true;
    }
    void cliOptionsAndCompleteRun() {
        QFETCH(bool, lan);
        QFETCH(bool, outputFirst);
        QFETCH(bool, existingFile);
        const QString address = lan ? qEnvironmentVariable("SMART_ELEVATOR_TEST_PRIVATE_IPV4") : "127.0.0.1";
        if (address.isEmpty())
            QSKIP("Host-only test interface not selected.");
        const auto csv = directory.filePath(QString::fromLatin1(QTest::currentDataTag()) + ".csv");
        if (existingFile) {
            QFile original(csv);
            QVERIFY(original.open(QIODevice::WriteOnly | QIODevice::NewOnly));
            QCOMPARE(original.write("original"), 8);
        }
        QStringList args{fixture, "1", "0", "70", "0"};
        const QStringList output{"--output", csv};
        if (outputFirst) args += output;
        if (lan) args << "--bind-private" << address;
        if (!outputFirst) args += output;
        QProcess cli, peer;
        cli.start(REMOTE_CLI_PATH, args);
        QTRY_VERIFY_WITH_TIMEOUT(cli.canReadLine(), 3000);
        const auto listener = QString::fromUtf8(cli.readLine()).trimmed();
        QVERIFY(listener.startsWith("Remote ETD live 1x; listening on " + address + ":"));
        const auto port = listener.section(':', -1);
        QVERIFY(port.toUShort() > 0);
        QStringList peerArgs{address, port};
        if (lan) peerArgs << "--allow-private";
        peer.start(ALLOCATOR_PEER_PATH, peerArgs);
        QVERIFY(peer.waitForStarted());
        QTRY_COMPARE_WITH_TIMEOUT(cli.state(), QProcess::NotRunning, 6000);
        QTRY_COMPARE(peer.state(), QProcess::NotRunning);
        QCOMPARE(peer.exitCode(), 0);
        QCOMPARE(cli.exitCode(), existingFile ? 2 : 0);
        const auto text=cli.readAllStandardOutput();
        QVERIFY(text.contains("completed=1"));
        QCOMPARE(text.contains("Exported "), !existingFile);
        if (existingFile) {
            QFile original(csv);
            QVERIFY(original.open(QIODevice::ReadOnly));
            QCOMPARE(original.readAll(), QByteArray("original"));
        }
        QVERIFY(QFileInfo(csv).size() > 0);
    }
    void cliInvalidLanArguments() {
        const QList<QStringList> invalid{
            {"--bind-private"}, {"--bind-private", "127.0.0.1"}, {"--bind-private", "0.0.0.0"},
            {"--bind-private", "10.0.0.1", "--bind-private", "10.0.0.2"},
            {"--bind-private", "--output"}, {"--unexpected", "value"}};
        for (const auto& options : invalid) {
            QProcess cli;
            cli.start(REMOTE_CLI_PATH, QStringList{fixture, "1", "0", "70", "0"} + options);
            QVERIFY(cli.waitForFinished(3000));
            QCOMPARE(cli.exitCode(), 2);
            QVERIFY(cli.readAllStandardOutput().isEmpty());
            QVERIFY(!cli.readAllStandardError().isEmpty());
        }
    }

    void hostOnlyLanSession_data() {
        QTest::addColumn<QString>("peerMode");
        QTest::newRow("traced GUI with legacy peer") << QString("trace_delay");
        QTest::newRow("tracing off") << QString("untraced");
        QTest::newRow("disconnect after decision") << QString("drop");
    }
    void hostOnlyLanSession() {
        const auto address = qEnvironmentVariable("SMART_ELEVATOR_TEST_PRIVATE_IPV4");
        if (address.isEmpty())
            QSKIP("Set SMART_ELEVATOR_TEST_PRIVATE_IPV4 to an assigned host-only interface to test LAN binding.");
        QFETCH(QString, peerMode);
        MainWindow w;
        configure(w);
        w.findChild<QComboBox*>("allocationPolicy")->setCurrentIndex(remoteLanSelection);
        w.findChild<QLineEdit*>("privateBindAddress")->setText(address);
        auto* toggle=w.findChild<QCheckBox*>("espTraceEnabled");
        QVERIFY(toggle && toggle->isChecked());
        const bool traced=peerMode!="untraced";
        toggle->setChecked(traced);
        w.findChild<QPushButton*>("startButton")->click();
        auto* trace=w.findChild<TraceWindow*>();
        QCOMPARE(trace!=nullptr,traced);
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0) && w.latest(0)->remote_port, 3000);
        QVERIFY(w.latest(0)->remote && !w.latest(1));
        QVERIFY(w.findChild<QLabel*>("comparisonSummary")->text().contains(address + ":"));
        QProcess peer;
        peer.start(TEST_PEER_PATH, {address, QString::number(w.latest(0)->remote_port), peerMode});
        QVERIFY(peer.waitForStarted());
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->terminal, 6000);
        QTRY_COMPARE(peer.state(), QProcess::NotRunning);
        QCOMPARE(peer.exitCode(), 0);
        const auto result = w.completedResult(0);
        QVERIFY(result && !w.completedResult(1));
        if (peerMode == "drop") {
            QVERIFY(result->outcome == RunOutcome::failed);
            QVERIFY(!result->evaluation.total_s);
        } else {
            QVERIFY(result->outcome == RunOutcome::completed);
            QCOMPARE(result->evaluation.completed, std::size_t(1));
            QVERIFY(result->evaluation.total_s);
        }
        if(traced){
            QTRY_VERIFY_WITH_TIMEOUT(!w.findChild<QPushButton*>("openTraceReport")->isHidden(),3000);
            ReportOpener opener;
            w.findChild<QPushButton*>("openTraceReport")->click();
            QCOMPARE(opener.opened.toLocalFile(),trace->reportPath());
            QFile file(QFileInfo(trace->reportPath()).dir().filePath("summary.json"));
            QVERIFY(file.open(QIODevice::ReadOnly));
            auto summary=QJsonDocument::fromJson(file.readAll()).object();
            QCOMPARE(summary["completed"].toInteger(),qint64(result->evaluation.completed));
            const auto samples=summary["pc_round_trips"].toArray();
            QCOMPARE(samples.size(),peerMode=="drop"?0:1);
            if(!samples.empty()){
                const auto sample=samples.first().toObject();
                QCOMPARE(sample["elevator_id"].toString(),QString("A"));
                QVERIFY(sample["round_trip_ms"].toDouble()>=290);
            }
        }
    }
    void tracedResetAndClose(){
        const auto address=qEnvironmentVariable("SMART_ELEVATOR_TEST_PRIVATE_IPV4");
        if(address.isEmpty())QSKIP("Requires an assigned private host-only interface");
        MainWindow w;
        w.show();
        configure(w);
        w.findChild<QComboBox*>("allocationPolicy")->setCurrentIndex(remoteLanSelection);
        w.findChild<QLineEdit*>("privateBindAddress")->setText(address);
        auto* start=w.findChild<QPushButton*>("startButton");
        start->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0) && w.latest(0)->remote_port,3000);
        auto* trace=w.findChild<TraceWindow*>();QVERIFY(trace);
        QSignalSpy first(trace,&TraceWindow::reportSaved);
        w.findChild<QPushButton*>("resetButton")->click();
        QVERIFY(!start->isEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(first.size(),1,3000);
        QVERIFY(start->isEnabled());
        QVERIFY(w.findChild<QPushButton*>("openTraceReport")->isHidden());
        const auto firstFile=trace->reportPath();
        QFile summary(QFileInfo(firstFile).dir().filePath("summary.json"));QVERIFY(summary.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(summary.readAll()).object()["run_status"].toString(),"Cancelled");
        start->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0) && w.latest(0)->remote_port,3000);
        auto* next=w.findChild<TraceWindow*>();QVERIFY(next);
        QSignalSpy second(next,&TraceWindow::reportSaved);
        w.close();
        QTRY_COMPARE_WITH_TIMEOUT(second.size(),1,3000);
        QVERIFY(next->reportPath()!=firstFile && QFileInfo::exists(next->reportPath()));
        QTRY_VERIFY(!w.isVisible());
    }
    void pendingCancelResetAndClose() {
        auto w = std::make_unique<MainWindow>();
        w->show();
        configure(*w);
        w->findChild<QPushButton *>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0) && w->latest(0)->remote_port, 3000);
        ProcessPeer peer(TEST_PEER_PATH, w->latest(0)->remote_port, "blocked");
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0)->allocation_status == "Pending remote ETD response", 3000);
        w->findChild<QPushButton *>("stopButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0)->terminal, 1000);
        QCOMPARE(w->latest(0)->status, std::string("Cancelled"));
        QVERIFY(!w->latest(0)->evaluation.total_s);
        w->findChild<QPushButton *>("resetButton")->click();
        QVERIFY(!w->latest(0));
        w->findChild<QPushButton *>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0) && w->latest(0)->remote_port, 3000);
        ProcessPeer other(TEST_PEER_PATH, w->latest(0)->remote_port, "blocked");
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0)->allocation_status == "Pending remote ETD response", 3000);
        QElapsedTimer timer;
        timer.start();
        w.reset();
        QVERIFY2(timer.elapsed() < 1500, "Remote close waited for the network deadline");
        MainWindow setup;
        configure(setup);
        setup.findChild<QPushButton *>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(setup.latest(0), 3000);
        setup.findChild<QPushButton *>("resetButton")->click();
        QVERIFY(!setup.latest(0));
    }
};
QTEST_MAIN(RemoteGuiTests)
#include "qt_remote_tests.moc"
