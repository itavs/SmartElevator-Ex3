#include "smartelevator/run_coordinator.hpp"
#include "trace_window.hpp"
#include <QFile>
#include <QJsonDocument>
#include <QLineEdit>
#include <QTableView>
#include <QTemporaryDir>
#include <QUdpSocket>
#include <QtTest>

using namespace smartelevator;
namespace {
const QString token = "TE1_0123456789abcdef0123456789abcdef";
QByteArray read(const QString &name) {
    QFile f(name);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
}
void send(QUdpSocket &socket, TraceWindow &view, int seq, QString kind, QJsonObject values = {},
          QString request = "R1") {
    values["v"] = 1;
    values["session"] = token;
    values["seq"] = seq;
    values["kind"] = kind;
    values["request_id"] = request;
    QByteArray bytes = QJsonDocument(values).toJson(QJsonDocument::Compact);
    QCOMPARE(socket.writeDatagram(bytes, QHostAddress::LocalHost, view.boundPort()), qint64(bytes.size()));
}
QJsonObject summary(TraceWindow &w) {
    return QJsonDocument::fromJson(read(QFileInfo(w.reportPath()).dir().filePath("summary.json"))).object();
}
} // namespace
class TraceTests : public QObject {
    Q_OBJECT
  private slots:
    void captureAndReport() {
        QTemporaryDir dir;
        TraceWindow w(token, "127.0.0.1", 0, {{"password", "EXCLUDE_FROM_REPORT"}}, {{"count", 1}}, nullptr,
                      dir.path());
        QVERIFY(w.boundPort());
        w.show();
        QUdpSocket sender;
        send(sender, w, 1, "hello",
             {{"chip", "test fixture"},
              {"firmware", "test"},
              {"idf", "fixture"},
              {"wifi_key", "EXCLUDE_FROM_REPORT"}},
             "");
        send(sender, w, 2, "begin", {{"src", 0}, {"dst", 2}, {"time_s", 1}});
        send(sender, w, 4, "decision",
             {{"elevator_id", "<A>"}, {"reason", "smallest ETD"}, {"retained", false}});
        send(sender, w, 3, "candidate",
             {{"elevator_id", "<A>"},
              {"score_s", 4.25},
              {"eligible", true},
              {"reason", "first"},
              {"risk", false},
              {"leading", true},
              {"full", false}});
        send(sender, w, 3, "candidate",
             {{"elevator_id", "<A>"},
              {"score_s", 4.25},
              {"eligible", true},
              {"reason", "first"},
              {"risk", false},
              {"leading", true},
              {"full", false}});
        auto *view = w.findChild<QTableView *>("deviceTraceTable");
        QVERIFY(view);
        QTRY_COMPARE(view->model()->rowCount(), 4);
        w.findChild<QLineEdit *>("traceSearch")->setText("4.25");
        QCOMPARE(view->model()->rowCount(), 1);
        auto result = std::make_shared<RunResult>(10);
        result->outcome = RunOutcome::cancelled;
        QSignalSpy saved(&w, &TraceWindow::reportSaved);
        w.finish("Cancelled", result, {{QJsonObject{{"request_id", "R1"}, {"round_trip_ms", 12.5}}}});
        send(sender, w, 5, "end",
             {{"duration_us", 25},
              {"stack_free_min_bytes", 700},
              {"heap_free_bytes", 250000},
              {"heap_min_bytes", 220000}});
        send(sender, w, 6, "close", {{"dropped", 0}, {"normal", true}}, "");
        QTRY_COMPARE(saved.count(), 1);
        auto s = summary(w);
        QCOMPARE(s["records"].toInt(), 6);
        QCOMPARE(s["duplicate_packets"].toInt(), 1);
        QVERIFY(s["trace_complete"].toBool());
        QCOMPARE(s["run_status"].toString(), "Cancelled");
        QCOMPARE(s["pc_request_round_trip_ms"].toObject()["median"].toDouble(), 12.5);
        QCOMPARE(s["allocator_elapsed_us"].toObject()["median"].toInt(), 25);
        auto html = read(w.reportPath());
        QVERIFY(html.contains("&lt;A&gt;"));
        QVERIFY(!html.contains("EXCLUDE_FROM_REPORT"));
        auto evidence = read(QFileInfo(w.reportPath()).dir().filePath("allocation_trace.jsonl"));
        QVERIFY(!evidence.contains("EXCLUDE_FROM_REPORT"));
        auto rows = evidence.trimmed().split('\n');
        QCOMPARE(rows.size(), 6);
        for (int i = 0; i < rows.size(); ++i)
            QCOMPARE(QJsonDocument::fromJson(rows[i]).object()["seq"].toInt(), i + 1);
    }
    void partialAndSessionIsolation() {
        QTemporaryDir dir;
        TraceWindow w(token, "127.0.0.1", 0, {}, {}, nullptr, dir.path());
        QUdpSocket sender;
        sender.writeDatagram(R"({"v":1,"session":"other","seq":1,"kind":"hello"})", QHostAddress::LocalHost,
                             w.boundPort());
        send(sender, w, 3, "begin", {{"src", 1}, {"dst", 0}, {"time_s", 0}});
        QTRY_COMPARE(w.findChild<QTableView *>()->model()->rowCount(), 1);
        w.finish("Peer disconnected");
        w.finishNow();
        auto s = summary(w);
        QCOMPARE(s["records"].toInt(), 1);
        QCOMPARE(s["sequence_gaps"].toInt(), 2);
        QVERIFY(!s["trace_complete"].toBool());
        QVERIFY(!s["trace_issues"].toArray().isEmpty());
        QCOMPARE(s["allocator_elapsed_us"].toObject()["count"].toInt(), 0);
        TraceWindow next(token, "0.0.0.0", 0, {}, {}, nullptr, dir.path());
        QCOMPARE(next.boundPort(), quint16(0));
        next.finishNow();
        QVERIFY(!next.reportPath().isEmpty());
        QVERIFY(next.reportPath() != w.reportPath());
        QVERIFY(!summary(next)["trace_complete"].toBool());
    }
};
QTEST_MAIN(TraceTests)
#include "qt_trace_tests.moc"
