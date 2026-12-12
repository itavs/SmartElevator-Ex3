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
    void capture(MainWindow& window, const QString& name){
        const QString directory=qEnvironmentVariable("SMART_ELEVATOR_SCREENSHOT_DIR");
        if(directory.isEmpty())return;
        QVERIFY(QDir().mkpath(directory));
        QVERIFY(window.grab().save(QDir(directory).filePath(name+".png")));
    }
private slots:
    void dashboardModesAndActiveRun(){
        MainWindow w;
        w.resize(1240,820);
        w.show();
        auto* policy=w.findChild<QComboBox*>("allocationPolicy");
        auto* speed=w.findChild<QComboBox*>("playbackSpeed");
        const std::array<QGraphicsView*,2> views={w.findChild<QGraphicsView*>("etdBuilding"),
                                                  w.findChild<QGraphicsView*>("nearestBuilding")};
        QVERIFY(views[0]&&views[1]);
        QCOMPARE(policy->currentIndex(),2);
        QVERIFY(views[0]->isVisible()&&views[1]->isVisible());
        speed->setCurrentIndex(2);
        for(int remote:{remoteLoopbackSelection,remoteLanSelection}){
            policy->setCurrentIndex(remote);
            QVERIFY(views[0]->isVisible()&&!views[1]->isVisible());
            QCOMPARE(speed->currentData().toDouble(),1.0);
            QVERIFY(!speed->isEnabled());
            QCOMPARE(w.findChild<QLineEdit*>("privateBindAddress")->isVisible(),remote==remoteLanSelection);
            QCOMPARE(w.findChild<QPushButton*>("startButton")->text(),QString("Start listening"));
        }
        policy->setCurrentIndex(1);
        QVERIFY(!views[0]->isVisible()&&views[1]->isVisible());
        QVERIFY(speed->isEnabled());
        QCOMPARE(speed->currentData().toDouble(),4.0);
        policy->setCurrentIndex(0);
        w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.latest(0)&&w.latest(0)->last_assignment&&
            std::any_of(w.latest(0)->elevators.begin(),w.latest(0)->elevators.end(),
                [](const auto& car){return car.physical.phase==PhysicalPhase::moving;}),10000);
        w.findChild<QPushButton*>("pauseButton")->click();
        QTRY_VERIFY(w.latest(0)->paused);
        QVERIFY(!w.latest(1));
        QVERIFY(w.findChild<QTreeWidget*>("recentEvents")->topLevelItemCount()>0);
        capture(w,"local-dispatch");
        w.resize(900,660);
        QCoreApplication::processEvents();
        QVERIFY(views[0]->viewport()->width()>700);
        capture(w,"compact");
    }
    void doorAndMotionRendering(){
        BuildingView view;
        view.resize(480,420);
        view.show();
        QCoreApplication::processEvents();
        GuiSnapshot s{};
        s.min_floor=0;s.max_floor=2;s.floor_labels={0,1,2};s.next_boundary_s=2;
        ElevatorDisplay car{};
        car.id="Cedar";car.max_persons=6;car.max_weight_kg=480;
        car.phase_end_s=2;car.physical.phase=PhysicalPhase::opening;
        s.elevators={car};
        auto render=[&](double time){
            view.present({1,1,0,time,std::make_shared<const GuiSnapshot>(s)});
            return view.viewport()->grab().toImage();
        };
        const auto closed=render(0), half=render(1), open=render(2);
        QVERIFY(closed!=half&&half!=open);
        QCOMPARE(render(5),open); // cannot move beyond the next causal boundary
        s.elevators[0].physical.phase=PhysicalPhase::closing;
        auto closingStart=render(0),closingEnd=render(2);
        QVERIFY(closingStart!=closingEnd);
        s.elevators[0].physical.phase=PhysicalPhase::moving;
        s.elevators[0].motion=MotionSegment{0,2,0,2,2,1,0,2};
        QVERIFY(render(0)!=render(1));
        s.elevators[0].physical.phase=PhysicalPhase::entering;
        auto boarding=render(2);
        s.elevators[0].physical.phase=PhysicalPhase::exiting;
        QVERIFY(boarding!=render(2));
        auto unassigned=render(2);
        s.last_assignment=DisplayAssignment{"R1","Cedar",0,2};
        QVERIFY(unassigned!=render(2));
    }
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
        QVERIFY(w.latest(0)->last_assignment);
        QCOMPARE(w.latest(0)->journal_size,w.completedResult(0)->journal.records().size());
        capture(w,"comparison-completed");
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
    void standaloneNearest(){
        MainWindow w;
        w.show();
        w.findChild<QComboBox*>("allocationPolicy")->setCurrentIndex(1);
        w.findChild<QSpinBox*>("requestCount")->setValue(1);
        w.findChild<QLineEdit*>("horizonSeconds")->setText("0");
        w.findChild<QComboBox*>("playbackSpeed")->setCurrentIndex(4);
        w.findChild<QPushButton*>("startButton")->click();
        QTRY_VERIFY_WITH_TIMEOUT(w.completedResult(1),5000);
        QCOMPARE(w.completedResult(1)->outcome,RunOutcome::completed);
        QCOMPARE(w.completedResult(1)->evaluation.completed,std::size_t(1));
        QVERIFY(!w.latest(0));QVERIFY(!w.completedResult(0));
        QVERIFY(w.findChild<QWidget*>("nearestBuilding")->isVisible());
    }
    void localImportedDemand_data(){
        QTest::addColumn<int>("mode");
        QTest::newRow("ETD")<<0;
        QTest::newRow("Nearest")<<1;
        QTest::newRow("Compare")<<2;
    }
    void localImportedDemand(){
        QFETCH(int,mode);
        QTemporaryDir d;
        const QString path=d.filePath(QString::fromUtf8("originals testé.csv"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("request_id,time_s,src,dst\n\"E,01\",0.125,0,2\nE-02,0.125,2,0\n");
        file.close();
        MainWindow w;
        w.show();
        w.findChild<QComboBox*>("allocationPolicy")->setCurrentIndex(mode);
        w.findChild<QComboBox*>("playbackSpeed")->setCurrentIndex(4);
        auto* count=w.findChild<QSpinBox*>("requestCount");
        count->setValue(5000);
        auto* horizon=w.findChild<QLineEdit*>("horizonSeconds");
        horizon->setText("not a generator horizon");
        auto* source=w.findChild<QComboBox*>("requestSource");
        auto* input=w.findChild<QLineEdit*>("requestCsvPath");
        auto* start=w.findChild<QPushButton*>("startButton");
        auto* status=w.findChild<QLabel*>("requestSourceStatus");
        QCOMPARE(source->currentIndex(),0);
        source->setCurrentIndex(1);
        QVERIFY(!count->isEnabled() && !horizon->isEnabled() && !start->isEnabled());
        input->setText(d.filePath("missing.csv"));
        QTRY_VERIFY(status->text().contains("failed"));QVERIFY(!start->isEnabled());
        input->setText(path);
        QTRY_VERIFY(status->text().contains("2 validated"));
        QVERIFY(start->isEnabled());
        // A validated run uses a snapshot even if the private source subsequently changes.
        QVERIFY(file.open(QIODevice::Truncate | QIODevice::WriteOnly));
        file.write("discarded later edit");file.close();
        start->click();
        for(std::size_t channel=0;channel<2;++channel){
            if(mode!=2 && mode!=int(channel))continue;
            QTRY_VERIFY_WITH_TIMEOUT(w.completedResult(channel),5000);
            const auto& result=*w.completedResult(channel);
            QCOMPARE(result.evaluation.completed,std::size_t(2));
            QCOMPARE(result.registry.trips()[0].original.request_id,std::string("E,01"));
            QCOMPARE(result.registry.trips()[1].original.time_ms,std::uint64_t(125));
        }
        source->setCurrentIndex(0);
        QVERIFY(count->isEnabled() && horizon->isEnabled());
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
