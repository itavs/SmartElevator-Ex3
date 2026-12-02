#include "main_window.hpp"
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include "simulation_trace.hpp"
#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
using namespace smartelevator;
class GuiTests:public QObject {
    Q_OBJECT
private slots:
    void controlsAndComparison(){
        MainWindow w;w.show();
        auto* speed=w.findChild<QComboBox*>("playbackSpeed");QVERIFY(speed);speed->setCurrentIndex(0);
        w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)&&w.latest(1),10000);
        w.findChild<QPushButton*>("pauseButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->paused&&w.latest(1)->paused,3000);
        const double time=w.latest(0)->virtual_time_s;const auto sequence=w.latest(0)->sequence;
        QTest::qWait(100);QCOMPARE(w.latest(0)->virtual_time_s,time);
        w.resize(1120,740);QTest::qWait(50);QCOMPARE(w.latest(0)->virtual_time_s,time);
        w.findChild<QPushButton*>("stepButton")->click();QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->sequence>sequence,3000);QVERIFY(w.latest(0)->paused);
        speed->setCurrentIndex(4);w.findChild<QPushButton*>("resumeButton")->click();
        w.showMinimized();QTest::qWait(60);w.showNormal();
        // Deliberately block rendering while the worker continues; the mailbox coalesces frames only.
        QThread::msleep(200);
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)->terminal&&w.latest(1)->terminal,15000);
        QCOMPARE(w.latest(0)->evaluation.completed,std::size_t(20));QCOMPARE(w.latest(1)->evaluation.completed,std::size_t(20));
        QCOMPARE(*w.latest(0)->evaluation.total_s,1224.5798534073192);QCOMPARE(*w.latest(1)->evaluation.total_s,1451.8569231836666);
        QVERIFY(*w.latest(0)->evaluation.total_s==1224.5798534073192);QVERIFY(*w.latest(1)->evaluation.total_s==1451.8569231836666);
        QCOMPARE(w.latest(0)->actual_stops,std::size_t(40));QVERIFY(w.latest(0)->recent_events.size()<=64);
        const auto config=std::get<SimulationConfig>(loadConfig(w.findChild<QLineEdit*>("configPath")->text().toStdString()));
        const auto originals=std::get<std::vector<Request>>(generateRequests(config,{20,30000}));
        for(std::size_t i=0;i<2;++i){QVERIFY(w.completedResult(i));auto headless=RunCoordinator::run(config,originals,{70},i==0?AllocationPolicy::estimated_destination:AllocationPolicy::nearest_source);QVERIFY(std::holds_alternative<RunResult>(headless));QCOMPARE(simulation_test::fullTrace(*w.completedResult(i)),simulation_test::fullTrace(std::get<RunResult>(headless)));}
        w.findChild<QPushButton*>("resetButton")->click();QVERIFY(!w.latest(0));
        w.findChild<QSpinBox*>("requestCount")->setValue(0);w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)&&w.latest(1)&&w.latest(0)->terminal&&w.latest(1)->terminal,5000);QCOMPARE(w.latest(0)->evaluation.originals,std::size_t(0));
        w.findChild<QPushButton*>("resetButton")->click();w.findChild<QSpinBox*>("requestCount")->setValue(2);w.findChild<QDoubleSpinBox*>("passengerWeight")->setValue(10000);w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)&&w.latest(0)->terminal,5000);QVERIFY(!w.latest(0)->evaluation.total_s);QCOMPARE(w.latest(0)->status,std::string("Incomplete"));
        w.findChild<QPushButton*>("resetButton")->click();w.findChild<QLineEdit*>("configPath")->setText("missing-configuration.json");w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.findChild<QLabel*>("runStatus")->text().startsWith("Error:"),5000);QVERIFY(!w.latest(0));
    }
    void cancellationResetAndShutdown(){
        auto w=std::make_unique<MainWindow>();w->show();w->findChild<QComboBox*>("playbackSpeed")->setCurrentIndex(0);w->findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0),10000);w->findChild<QPushButton*>("stopButton")->click();QTRY_VERIFY_WITH_TIMEOUT(w->latest(0)->terminal,5000);QCOMPARE(w->latest(0)->status,std::string("Cancelled"));QVERIFY(!w->latest(0)->evaluation.total_s);
        for(int n=0;n<3;++n){w->findChild<QPushButton*>("resetButton")->click();w->findChild<QSpinBox*>("requestCount")->setValue(0);w->findChild<QPushButton*>("startButton")->click();QTRY_VERIFY_WITH_TIMEOUT(w->latest(0)&&w->latest(0)->terminal,5000);QCOMPARE(w->latest(0)->evaluation.originals,std::size_t(0));}
        w->findChild<QPushButton*>("resetButton")->click();w->findChild<QSpinBox*>("requestCount")->setValue(5000);w->findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0),10000);QElapsedTimer timer;timer.start();w.reset();QVERIFY2(timer.elapsed()<5000,"Worker shutdown was unexpectedly blocked");
        w=std::make_unique<MainWindow>();w->show();w->findChild<QComboBox*>("playbackSpeed")->setCurrentIndex(0);w->findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w->latest(0),10000);w->findChild<QPushButton*>("pauseButton")->click();QTRY_VERIFY_WITH_TIMEOUT(w->latest(0)->paused,3000);w.reset();
    }
    void manyElevatorsAndHugeFloorRange(){
        QFile source("examples/simulation-config.example.json");QVERIFY(source.open(QIODevice::ReadOnly));auto document=QJsonDocument::fromJson(source.readAll());auto root=document.object();auto building=root["building"].toObject();auto cars=building["elevators"].toArray();auto original=cars[0].toObject();
        for(int n=2;n<8;++n){auto copy=original;copy["id"]=QString("Car-%1").arg(n);cars.append(copy);}building["elevators"]=cars;QJsonObject floors;floors["min"]=-2;floors["max"]=1000000;building["floors"]=floors;root["building"]=building;
        QTemporaryDir directory;QFile file(directory.filePath("many.json"));QVERIFY(file.open(QIODevice::WriteOnly));file.write(QJsonDocument(root).toJson());file.close();
        MainWindow w;w.show();w.findChild<QLineEdit*>("configPath")->setText(file.fileName());w.findChild<QComboBox*>("allocationPolicy")->setCurrentIndex(0);w.findChild<QSpinBox*>("requestCount")->setValue(0);w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)&&w.latest(0)->terminal,5000);QCOMPARE(w.latest(0)->elevators.size(),std::size_t(8));QVERIFY(w.latest(0)->floor_labels.size()<=32);QVERIFY(!w.latest(1));
    }
};
QTEST_MAIN(GuiTests)
#include "qt_gui_tests.moc"
