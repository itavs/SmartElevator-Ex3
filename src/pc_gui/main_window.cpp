#include "main_window.hpp"
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QGridLayout>
#include <QHeaderView>
#include <QSplitter>
#include <QVBoxLayout>
#include <QScrollBar>
#include <QScreen>

namespace smartelevator {
namespace {
QString eventName(EventKind kind){switch(kind){case EventKind::request_created:return "Request created";case EventKind::request_released:return "Request released";case EventKind::allocation_computed:return "Allocation computed";case EventKind::remote_response_received:return "Remote response received (compute time unknown)";case EventKind::response_received:return "Assigned / response received";case EventKind::plan_accepted:return "Plan accepted";case EventKind::motion_started:return "Motion started";case EventKind::actual_stop:return "Actual stop";case EventKind::doors_open:return "Doors open";case EventKind::pickup:return "Pickup / entry starts";case EventKind::boarding_complete:return "Boarding complete";case EventKind::destination_complete:return "Destination complete";case EventKind::physical_exit:return "Physical exit";case EventKind::pickup_failed:return "Failed pickup";case EventKind::doors_closed:return "Doors closed";case EventKind::infeasible_trip:return "Physically infeasible trip";case EventKind::run_incomplete:return "Run incomplete";}return "Event";}
}
MainWindow::MainWindow(QWidget* parent):QMainWindow(parent),worker_(new SimulationWorker(mailbox_)){
    setWindowTitle("SmartElevator — Simulation Lab");const auto screen=QGuiApplication::primaryScreen()->availableGeometry();resize(std::min(1440,screen.width()-20),std::min(920,screen.height()-10));setMinimumSize(1080,700);
    auto* root=new QWidget(this);setCentralWidget(root);auto* layout=new QVBoxLayout(root);layout->setContentsMargins(16,12,16,12);layout->setSpacing(8);
    auto* header=new QHBoxLayout;auto* title=new QLabel("SMART ELEVATOR  /  Simulation Lab");title->setStyleSheet("font-size:23px;font-weight:600;color:#f1f5f9");header->addWidget(title);header->addStretch();status_=new QLabel("Ready · demonstration preset");status_->setObjectName("runStatus");header->addWidget(status_);layout->addLayout(header);
    auto* config=new QGroupBox("Scenario — explicit run inputs (editable demonstration preset)");auto* grid=new QGridLayout(config);
    path_=new QLineEdit;path_->setObjectName("configPath");QString example=QDir::current().filePath("examples/simulation-config.example.json");if(!QFileInfo::exists(example))example=QCoreApplication::applicationDirPath()+"/examples/simulation-config.example.json";path_->setText(example);
    auto* browse=new QPushButton("Browse JSON...");connect(browse,&QPushButton::clicked,this,[this]{auto file=QFileDialog::getOpenFileName(this,"Select SimulationConfig",path_->text(),"JSON (*.json)");if(!file.isEmpty())path_->setText(file);});
    grid->addWidget(new QLabel("Configuration"),0,0);grid->addWidget(path_,0,1,1,7);grid->addWidget(browse,0,8);
    count_=new QSpinBox;count_->setObjectName("requestCount");count_->setRange(0,5000);count_->setValue(20);
    horizon_=new QLineEdit("30.000");horizon_->setObjectName("horizonSeconds");horizon_->setMaximumWidth(130);
    weight_=new QDoubleSpinBox;weight_->setObjectName("passengerWeight");weight_->setRange(0.01,1000000);weight_->setDecimals(2);weight_->setValue(70);weight_->setSuffix(" kg");
    policy_=new QComboBox;policy_->setObjectName("allocationPolicy");policy_->addItems({"Queue-aware ETD","Nearest source","Compare both","Remote ETD (loopback, live 1x)","Remote ETD (ESP32 LAN, live 1x)"});policy_->setCurrentIndex(2);
    grid->addWidget(new QLabel("Original requests"),1,0);grid->addWidget(count_,1,1);grid->addWidget(new QLabel("Horizon (seconds)"),1,2);grid->addWidget(horizon_,1,3);grid->addWidget(new QLabel("Each passenger"),1,4);grid->addWidget(weight_,1,5);grid->addWidget(new QLabel("Allocation"),1,6);grid->addWidget(policy_,1,7,1,2);layout->addWidget(config);
    remote_port_=new QSpinBox;remote_port_->setObjectName("remotePort");remote_port_->setRange(0,65535);remote_port_->setValue(3333);remote_port_->setEnabled(false);
    grid->addWidget(new QLabel("Remote TCP port (0 = automatic)"),2,0,1,3);grid->addWidget(remote_port_,2,3);
    private_ipv4_=new QLineEdit;
    private_ipv4_->setObjectName("privateBindAddress");
    private_ipv4_->setPlaceholderText("PC address on trusted LAN");
    grid->addWidget(new QLabel("PC LAN IPv4"),2,4);
    grid->addWidget(private_ipv4_,2,5,1,3);
    auto* controls=new QHBoxLayout;
    auto button=[&](QString text,QString name){auto* b=new QPushButton(text);b->setObjectName(name);controls->addWidget(b);return b;};
    start_=button("Start","startButton");pause_=button("Pause","pauseButton");resume_=button("Resume","resumeButton");step_=button("Single step","stepButton");stop_=button("Stop","stopButton");auto* resetButton=button("Reset","resetButton");controls->addStretch();controls->addWidget(new QLabel("Playback"));
    speed_=new QComboBox;speed_->setObjectName("playbackSpeed");for(double speed:{0.25,1.0,4.0,20.0,200.0})speed_->addItem(QString::number(speed)+"x",speed);speed_->setCurrentIndex(3);controls->addWidget(speed_);layout->addLayout(controls);
    connect(start_,&QPushButton::clicked,this,&MainWindow::start);connect(resetButton,&QPushButton::clicked,this,&MainWindow::reset);
    connect(pause_,&QPushButton::clicked,this,[this]{const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->pause(g);},Qt::QueuedConnection);});
    connect(resume_,&QPushButton::clicked,this,[this]{const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->resume(g);},Qt::QueuedConnection);});
    connect(step_,&QPushButton::clicked,this,[this]{const auto g=generation_;if(latest_[0]&&latest_[0]->snapshot->remote){pending_remote_step_=latest_[0]->snapshot->sequence;resume_->setEnabled(false);step_->setEnabled(false);}QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->step(g);},Qt::QueuedConnection);});
    connect(stop_,&QPushButton::clicked,this,[this]{const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->cancel(g);},Qt::QueuedConnection);});
    connect(speed_,&QComboBox::currentIndexChanged,this,[this]{const auto g=generation_;const double speed=speed_->currentData().toDouble();QMetaObject::invokeMethod(worker_,[w=worker_,g,speed]{w->setSpeed(g,speed);},Qt::QueuedConnection);});
    connect(policy_,&QComboBox::currentIndexChanged,this,[this]{updateControls(false);});
    metrics_=new QTableWidget(2,9);metrics_->setObjectName("metricsTable");metrics_->setHorizontalHeaderLabels({"Policy","Status","Original / released","Completed","Pending","Failed / retry wait","Actual stops","Virtual time","Call → destination"});metrics_->verticalHeader()->hide();metrics_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);metrics_->setEditTriggers(QAbstractItemView::NoEditTriggers);metrics_->setSelectionMode(QAbstractItemView::NoSelection);metrics_->setMaximumHeight(118);for(int row=0;row<2;++row)for(int col=0;col<9;++col)metrics_->setItem(row,col,new QTableWidgetItem(col==0?(row==0?"ETD":"Nearest source"):"—"));layout->addWidget(metrics_);
    difference_=new QLabel("Append-only execution · no stop insertion or merging · compare outcomes, not nominal predictions");difference_->setObjectName("comparisonSummary");layout->addWidget(difference_);
    auto* splitter=new QSplitter(Qt::Horizontal);auto* left=new QGroupBox("QUEUE-AWARE ETD");auto* right=new QGroupBox("NEAREST SOURCE");auto* leftLayout=new QVBoxLayout(left);auto* rightLayout=new QVBoxLayout(right);etd_=new BuildingView;nearest_=new BuildingView;leftLayout->addWidget(etd_);rightLayout->addWidget(nearest_);splitter->addWidget(left);splitter->addWidget(right);layout->addWidget(splitter,1);
    auto* eventGroup=new QGroupBox("Recent activity — bounded view; complete evidence remains in the simulation journal");auto* eventLayout=new QVBoxLayout(eventGroup);events_=new QPlainTextEdit;events_->setObjectName("recentEvents");events_->setReadOnly(true);events_->setMaximumBlockCount(128);events_->setMaximumHeight(70);eventLayout->addWidget(events_);layout->addWidget(eventGroup);
    auto* hint=new QLabel("Drag to pan · Ctrl + wheel to zoom · Single step commits one causal action per active policy · playback never changes physical results");hint->setStyleSheet("color:#8aa0bc;font-size:11px");layout->addWidget(hint);
    setStyleSheet("QWidget{background:#0b1220;color:#dce6f5;font-family:'Segoe UI';font-size:12px;} QGroupBox{border:1px solid #26384f;border-radius:8px;margin-top:11px;padding-top:10px;} QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 5px;color:#93abc9;} QLineEdit,QSpinBox,QDoubleSpinBox,QComboBox,QPlainTextEdit{background:#152238;border:1px solid #33465f;border-radius:4px;padding:5px;} QPushButton{background:#1c304a;border:1px solid #38516e;border-radius:5px;padding:8px 16px;} QPushButton:hover{background:#294767;} QPushButton:disabled{color:#536780;border-color:#1c2a3c;} QPushButton#startButton{background:#087f8c;color:white;font-weight:600;} QHeaderView::section{background:#16263b;color:#a9bdd6;border:0;padding:6px;} QTableWidget{background:#0f1c2e;gridline-color:#23344a;border:1px solid #26384f;} QScrollBar{background:#142238;}");
    worker_->moveToThread(&thread_);connect(&thread_,&QThread::finished,worker_,&QObject::deleteLater);
    connect(worker_,&SimulationWorker::fault,this,[this](quint64 g,const QString& message){if(g!=generation_)return;status_->setText("Error: "+message);updateControls(false);});thread_.start();
    auto* pollTimer=new QTimer(this);connect(pollTimer,&QTimer::timeout,this,&MainWindow::poll);pollTimer->start(30);updateControls(false);
}
MainWindow::~MainWindow(){thread_.requestInterruption();if(thread_.isRunning()){QMetaObject::invokeMethod(worker_,[w=worker_]{w->shutdown();},Qt::BlockingQueuedConnection);thread_.quit();thread_.wait();}}
void MainWindow::updateControls(bool active){
    const int selection = policy_->currentIndex();
    start_->setEnabled(!active);
    pause_->setEnabled(active);
    resume_->setEnabled(active);
    step_->setEnabled(active);
    stop_->setEnabled(active);
    policy_->setEnabled(!active);
    remote_port_->setEnabled(!active && isRemoteSelection(selection));
    private_ipv4_->setEnabled(!active && selection == remoteLanSelection);
    speed_->setEnabled(!isRemoteSelection(selection));
}
void MainWindow::start(){
    pending_remote_step_.reset();
    ++generation_;mailbox_->reset(generation_);latest_={};etd_->clear();nearest_->clear();events_->clear();status_->setText("Preparing on simulation worker...");updateControls(true);
    for(int row=0;row<2;++row)for(int col=1;col<9;++col)metrics_->item(row,col)->setText("—");
    difference_->setText("Append-only execution · results appear only for this independent run");
    const auto g=generation_;const auto path=path_->text(),horizon=horizon_->text();const auto count=static_cast<std::uint64_t>(count_->value());const double weight=weight_->value(),speed=speed_->currentData().toDouble();const int policy=policy_->currentIndex();const auto remote_port=static_cast<std::uint16_t>(remote_port_->value());
    metrics_->item(0,0)->setText(isRemoteSelection(policy)?"Remote ETD":"ETD");
    const QString address=private_ipv4_->text().trimmed();
    QMetaObject::invokeMethod(worker_,[w=worker_,g,path,count,horizon,weight,policy,speed,remote_port,address]{w->start(g,path,count,horizon,weight,policy,remote_port,address);w->setSpeed(g,speed);},Qt::QueuedConnection);
}
void MainWindow::reset(){++generation_;mailbox_->reset(generation_);latest_={};etd_->clear();nearest_->clear();events_->clear();for(int r=0;r<2;++r)for(int c=1;c<9;++c)metrics_->item(r,c)->setText("—");status_->setText("Ready · reset to independent run state");difference_->setText("Append-only execution · no stop insertion or merging");updateControls(false);const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->reset(g);},Qt::QueuedConnection);}
void MainWindow::poll(){
    auto frames=mailbox_->take();bool changed=false;
    for(std::size_t i=0;i<2;++i)if(frames[i]&&frames[i]->generation==generation_&&(!latest_[i]||frames[i]->serial>latest_[i]->serial)){
        latest_[i]=std::move(frames[i]);changed=true;const auto& frame=*latest_[i];const auto& s=*frame.snapshot;(i==0?etd_:nearest_)->present(frame);
        const QString cells[]={QString::fromStdString(s.status),QString("%1 / %2").arg(s.evaluation.originals).arg(s.released_originals),QString::number(s.evaluation.completed),QString::number(s.evaluation.originals-s.evaluation.completed),QString("%1 / %2").arg(s.failed_attempts).arg(s.pending_retries),QString::number(s.actual_stops),QString::number(s.virtual_time_s,'f',3)+" s",s.evaluation.total_s?QString::number(*s.evaluation.total_s,'f',3)+" s":QString("Partial %1 s").arg(s.evaluation.partial_sum_s,0,'f',3)};
        for(int col=1;col<9;++col)metrics_->item(static_cast<int>(i),col)->setText(cells[col-1]);
        status_->setText(QString::fromStdString(s.status)+(s.reason.empty()?"":" · "+QString::fromStdString(s.reason)));
        if(s.remote&&!s.terminal){
            pause_->setEnabled(!s.paused);resume_->setEnabled(s.paused&&!s.pause_pending);step_->setEnabled(s.paused&&!s.pause_pending);speed_->setEnabled(false);
            if(pending_remote_step_){if(s.sequence>*pending_remote_step_&&s.paused&&!s.pause_pending)pending_remote_step_.reset();else {resume_->setEnabled(false);step_->setEnabled(false);}}
            const QString address=policy_->currentIndex()==remoteLanSelection?private_ipv4_->text().trimmed():QStringLiteral("127.0.0.1");
            difference_->setText(QString("Remote ETD · TCP %1:%2 · live 1x · measured network delay · no local comparison").arg(address).arg(s.remote_port));
        }
    }
    if(!changed)return;
    activity();
    bool any=false,all_terminal=true;for(const auto& frame:latest_)if(frame){any=true;all_terminal&=frame->snapshot->terminal;}if(any&&all_terminal)updateControls(false);
    if(latest_[0]&&latest_[1]&&latest_[0]->snapshot->evaluation.total_s&&latest_[1]->snapshot->evaluation.total_s){const double a=*latest_[0]->snapshot->evaluation.total_s,b=*latest_[1]->snapshot->evaluation.total_s;difference_->setText(QString("Complete-cohort comparison: nearest − ETD = %1 s   |   append-only scheduling; this is one scenario, not a universal ranking").arg(b-a,0,'f',3));}
}
void MainWindow::activity(){QStringList lines;for(std::size_t i=0;i<2;++i)if(latest_[i]){const auto& recent=latest_[i]->snapshot->recent_events;for(const auto& e:recent)lines<<QString("[%1] %2 s  %3  %4  %5  floor %6").arg(i==0?"ETD":"Nearest").arg(e.occurred_s,0,'f',3).arg(eventName(e.kind),QString::fromStdString(e.attempt_id),QString::fromStdString(e.elevator_id)).arg(e.floor);}events_->setPlainText(lines.join('\n'));events_->verticalScrollBar()->setValue(events_->verticalScrollBar()->maximum());}
} // namespace smartelevator
