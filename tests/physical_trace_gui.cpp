// Opt-in lab driver. It uses the actual GUI and waits for a provisioned board.
// No board reset, serial access or flash operation is performed by this program.
#include "main_window.hpp"
#include "trace_window.hpp"
#include <QApplication>
#include <QTimer>
#include <QFileInfo>
#include <iostream>

using namespace smartelevator;
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const auto args = app.arguments();
    if ((args.size()!=4 && args.size()!=5) || !args[2].toUShort() || !QFileInfo::exists(args[3]) ||
        (args.size()==5 && !QFileInfo::exists(args[4]))) {
        std::cerr << "Usage: physical_trace_gui PRIVATE_PC_IPV4 PORT CONFIG.json [REQUESTS.csv]\n";
        return 2;
    }
    MainWindow window;
    window.findChild<QComboBox*>("allocationPolicy")->setCurrentIndex(remoteLanSelection);
    window.findChild<QLineEdit*>("privateBindAddress")->setText(args[1]);
    window.findChild<QSpinBox*>("remotePort")->setValue(args[2].toUShort());
    window.findChild<QLineEdit*>("configPath")->setText(args[3]);
    window.findChild<QSpinBox*>("requestCount")->setValue(8);
    window.findChild<QLineEdit*>("horizonSeconds")->setText("12");
    window.findChild<QDoubleSpinBox*>("passengerWeight")->setValue(70);
    if(args.size()==5){
        window.findChild<QComboBox*>("requestSource")->setCurrentIndex(1);
        window.findChild<QLineEdit*>("requestCsvPath")->setText(args[4]);
    }
    window.show();
    auto onSaved = [&](const QString& report) {
        const auto result = window.completedResult(0);
        const auto completed = result ? result->evaluation.completed : 0;
        std::cout << "Completed " << completed << "/8; report: " << report.toStdString() << std::endl;
        app.exit(result && result->outcome == RunOutcome::completed && completed == 8
                 && QFileInfo::exists(report) ? 0 : 1);
    };
    bool started=false;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &app, [&]() {
        if(!started){
            auto* start=window.findChild<QPushButton*>("startButton");
            if(!start->isEnabled()){
                if(window.findChild<QLabel*>("requestSourceStatus")->text().contains("failed")){
                    std::cerr<<"Import validation failed\n";app.exit(2);
                }
                return;
            }
            started=true;start->click();
            auto* trace=window.findChild<TraceWindow*>();
            if(!trace || !trace->boundPort()){
                std::cerr<<"Trace listener unavailable\n";app.exit(2);return;
            }
            QObject::connect(trace,&TraceWindow::reportSaved,&app,onSaved);
        }
        if (window.latest(0) && window.latest(0)->remote_port) {
            poll.stop();
            std::cout << "Listening. Start the provisioned physical peer now." << std::endl;
        }
    });
    poll.start(25);
    QTimer::singleShot(195000, &app, [&]() { app.exit(3); });
    return app.exec();
}
