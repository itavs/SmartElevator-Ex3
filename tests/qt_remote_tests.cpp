#include "main_window.hpp"
#include "process_peer.hpp"
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
using namespace smartelevator;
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
        QCOMPARE(peer.wait(), 0);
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
