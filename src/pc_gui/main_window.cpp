#include "main_window.hpp"
#include "trace_window.hpp"
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QScreen>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QVBoxLayout>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QUuid>
#include <QUrl>

namespace smartelevator {
namespace {
QString eventName(EventKind kind){
    switch(kind){
    case EventKind::request_created:return "Request created";
    case EventKind::request_released:return "Request released";
    case EventKind::allocation_computed:return "Allocation computed";
    case EventKind::remote_response_received:return "Remote response received";
    case EventKind::response_received:return "Allocation received";
    case EventKind::plan_accepted:return "Stop plan accepted";
    case EventKind::motion_started:return "Motion started";
    case EventKind::actual_stop:return "Car stopped";
    case EventKind::doors_open:return "Doors open";
    case EventKind::pickup:return "Pickup · entry started";
    case EventKind::boarding_complete:return "Boarding complete";
    case EventKind::destination_complete:return "Destination reached";
    case EventKind::physical_exit:return "Passenger exited";
    case EventKind::pickup_failed:return "Pickup failed";
    case EventKind::doors_closed:return "Doors closed";
    case EventKind::infeasible_trip:return "Trip infeasible";
    case EventKind::run_incomplete:return "Run incomplete";
    }
    return "Event";
}

QLabel* caption(QString text,QString role){
    auto* label=new QLabel(text);
    label->setObjectName(role);
    label->setTextFormat(Qt::PlainText);
    return label;
}
QString seconds(double time){return QString::number(time,'f',3)+" s";}
void showStatus(QLabel* label,const QString& message,bool attention=false){
    label->setText(message);
    if(label->property("attention").toBool()==attention)return;
    label->setProperty("attention",attention);
    label->style()->unpolish(label);
    label->style()->polish(label);
}
const char* theme=R"(
QWidget {color:#e7eef1; font-family:'Segoe UI'; font-size:12px;}
QMainWindow, QWidget#dashboard {background:#0a121a;}
QLabel#brand {font-size:25px; font-weight:700; color:#f5f8f7;}
QLabel#mark {background:#65dfbc; color:#10221e; border-radius:6px; font-size:20px; font-weight:700;}
QLabel#runStatus {color:#9bebd3; background:#18332f; border-radius:5px; padding:5px 10px;}
QLabel#runStatus[attention="true"] {color:#ffc4a3; background:#3d2d28;}
QFrame#pane, QWidget#toolbar, QWidget#journal {background:#111c26; border:1px solid #33434d; border-radius:7px;}
QFrame#metric {background:#1b2a35; border-radius:5px;}
QLabel#policyTitle, QLabel#journalTitle {font-size:15px; font-weight:600;}
QLabel#metricTitle, QLabel#subtle, QLabel#comparisonSummary {color:#b0c2cb;}
QLabel#metricValue {color:#f1f5f6; font-size:17px; font-weight:600;}
QLabel#decision {color:#8be4ca; padding:2px 0;}
QLineEdit,QSpinBox,QDoubleSpinBox,QComboBox {background:#1b2a35; border:1px solid #405361; border-radius:4px; padding:4px 6px;}
QComboBox QAbstractItemView {background:#192934; selection-background-color:#29594e;}
QPushButton {background:#21323e; border:1px solid #40535f; border-radius:4px; padding:5px 12px;}
QPushButton:hover,QPushButton:checked {background:#304a55;}
QPushButton:focus,QComboBox:focus,QLineEdit:focus {border:1px solid #81d5be;}
QPushButton:disabled,QComboBox:disabled {color:#91a1ab; background:#18242e; border-color:#2c3b46;}
QPushButton#startButton:enabled {background:#61d9b6; color:#10251f; font-weight:700; border-color:#61d9b6;}
QTreeWidget {background:#111c26; alternate-background-color:#15222d; border:0; selection-background-color:#25483e;}
QHeaderView::section {background:#1b2a35; color:#bfced6; border:0; padding:2px 6px; text-align:left;}
QSplitter::handle {background:#0a121a;}
)";
}

// One independent simulation channel, including its own clock and objective.
class PolicyPane final : public QFrame {
public:
    PolicyPane(const QString& name,const QString& viewName){
        setObjectName("pane");
        auto* layout=new QVBoxLayout(this);
        layout->setContentsMargins(12,8,12,7);
        layout->setSpacing(4);
        auto* header=new QHBoxLayout;
        title=caption(name,"policyTitle");
        detail=caption("","subtle");
        detail->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        detail->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        header->addWidget(title);
        header->addWidget(detail,1);
        layout->addLayout(header);
        auto* cards=new QHBoxLayout;
        const QStringList names={"Passengers","Actual stops","Virtual time","Call → destination"};
        for(std::size_t i=0;i<values.size();++i){
            auto* card=new QFrame;
            card->setObjectName("metric");
            auto* stack=new QVBoxLayout(card);
            stack->setContentsMargins(7,4,7,4);
            stack->setSpacing(0);
            stack->addWidget(caption(names[int(i)],"metricTitle"));
            values[i]=caption("—","metricValue");
            stack->addWidget(values[i]);
            cards->addWidget(card,1);
        }
        layout->addLayout(cards);
        view=new BuildingView;
        view->setObjectName(viewName);
        layout->addWidget(view,1);
        decision=caption("Awaiting first allocation","decision");
        decision->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        layout->addWidget(decision);
    }
    void clear(){
        view->clear();
        for(auto* value:values){value->setText("—");value->setToolTip({});}
        detail->clear();
        decision->setText("Awaiting first allocation");
        decision->setToolTip({});
    }
    void present(const PresentationFrame& frame){
        const auto& s=*frame.snapshot;
        view->present(frame);
        const QString state=QString::fromStdString(s.status);
        detail->setText(QString::fromStdString(s.building_name)+"  ·  "+state);
        detail->setToolTip(detail->text());
        values[0]->setText(QString("%1 / %2").arg(s.evaluation.completed).arg(s.evaluation.originals));
        values[0]->setToolTip(QString("%1 released · %2 pending · %3 failed attempts · %4 waiting to retry")
            .arg(s.released_originals).arg(s.evaluation.originals-s.evaluation.completed)
            .arg(s.failed_attempts).arg(s.pending_retries));
        values[1]->setText(QString::number(s.actual_stops));
        values[2]->setText(seconds(s.virtual_time_s));
        values[3]->setText(s.evaluation.total_s?seconds(*s.evaluation.total_s):
            QString("%1 s · partial").arg(s.evaluation.partial_sum_s,0,'f',1));
        values[3]->setToolTip(s.evaluation.total_s?"Total for the complete original passenger cohort":
            "Partial sum for completed destinations only");
        if(s.last_assignment){
            const auto& a=*s.last_assignment;
            decision->setText(QString("%1  ·  %2 → %3     ○ Pickup %4   ◇ Destination %5")
                .arg(s.remote?"Latest remote decision":"Latest decision",QString::fromStdString(a.request_id),
                     QString::fromStdString(a.elevator_id)).arg(a.pickup).arg(a.destination));
            decision->setToolTip(decision->text());
        }
    }
    QLabel* title;
private:
    BuildingView* view;
    QLabel *detail,*decision;
    std::array<QLabel*,4> values;
};

MainWindow::MainWindow(QWidget* parent):QMainWindow(parent),worker_(new SimulationWorker(mailbox_)){
    setWindowTitle("SmartElevator | Simulation console");
    const auto screen=QGuiApplication::primaryScreen()->availableGeometry();
    resize(std::min(1440,screen.width()-16),std::min(920,screen.height()-48));
    auto* root=new QWidget(this);
    root->setObjectName("dashboard");
    setCentralWidget(root);
    auto* layout=new QVBoxLayout(root);
    layout->setContentsMargins(14,10,14,10);
    layout->setSpacing(7);
    auto* header=new QHBoxLayout;
    auto* mark=caption("↕","mark");
    mark->setAlignment(Qt::AlignCenter);
    mark->setFixedSize(32,32);
    header->addWidget(mark);
    header->addWidget(caption("SmartElevator","brand"));
    header->addWidget(caption("Simulation console","subtle"));
    header->addStretch();
    status_=caption("Ready","runStatus");
    status_->setWordWrap(true);
    header->addWidget(status_);
    layout->addLayout(header);

    auto* toolbar=new QWidget;
    toolbar->setObjectName("toolbar");
    auto* tools=new QVBoxLayout(toolbar);
    tools->setContentsMargins(10,6,10,6);
    auto* modes=new QHBoxLayout;
    policy_=new QComboBox;
    policy_->setObjectName("allocationPolicy");
    policy_->addItems({"Queue-aware ETD","Nearest source","Compare both","Remote ETD (loopback, live 1x)","Remote ETD (ESP32 LAN, live 1x)"});
    policy_->setCurrentIndex(2);
    modes->addWidget(caption("Allocation","subtle"));
    modes->addWidget(policy_);
    auto* configure=new QPushButton("Scenario settings");
    configure->setCheckable(true);
    modes->addWidget(configure);
    modes->addStretch();
    scenario_summary_=caption("","subtle");
    scenario_summary_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    scenario_summary_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    modes->addWidget(scenario_summary_,2);
    network_=new QWidget;
    auto* net=new QHBoxLayout(network_);
    net->setContentsMargins(0,0,0,0);
    lan_=new QWidget;
    auto* lanFields=new QHBoxLayout(lan_);
    lanFields->setContentsMargins(0,0,0,0);
    private_ipv4_=new QLineEdit;
    private_ipv4_->setObjectName("privateBindAddress");
    private_ipv4_->setPlaceholderText("Private IPv4");
    private_ipv4_->setMaximumWidth(140);
    lanFields->addWidget(caption("PC address","subtle"));
    lanFields->addWidget(private_ipv4_);
    trace_toggle_=new QCheckBox("Live trace");
    trace_toggle_->setObjectName("espTraceEnabled");
    trace_toggle_->setToolTip("Receive calculations from the ESP32 and save a local run report.");
    trace_toggle_->setChecked(true);
    lanFields->addWidget(trace_toggle_);
    net->addWidget(lan_);
    net->addWidget(caption("Port","subtle"));
    remote_port_=new QSpinBox;
    remote_port_->setObjectName("remotePort");
    remote_port_->setRange(0,65535);
    remote_port_->setValue(3333);
    remote_port_->setToolTip("Use 0 to select an available port");
    net->addWidget(remote_port_);
    modes->addWidget(network_);
    tools->addLayout(modes);

    settings_=new QWidget;
    auto* inputs=new QGridLayout(settings_);
    inputs->setContentsMargins(0,2,0,2);
    path_=new QLineEdit;
    path_->setObjectName("configPath");
    const QString example="examples/simulation-config.example.json";
    path_->setText(QFileInfo::exists(example)?example:QDir(QCoreApplication::applicationDirPath()).filePath(example));
    auto* browse=new QPushButton("Browse…");
    connect(browse,&QPushButton::clicked,this,[this]{
        const auto file=QFileDialog::getOpenFileName(this,"Select SimulationConfig",path_->text(),"JSON (*.json)");
        if(!file.isEmpty())path_->setText(file);
    });
    inputs->addWidget(caption("Configuration","subtle"),0,0);
    inputs->addWidget(path_,0,1,1,4);
    inputs->addWidget(browse,0,5);
    count_=new QSpinBox;
    count_->setObjectName("requestCount");
    count_->setRange(0,5000);
    count_->setValue(20);
    horizon_=new QLineEdit("30.000");
    horizon_->setObjectName("horizonSeconds");
    weight_=new QDoubleSpinBox;
    weight_->setObjectName("passengerWeight");
    weight_->setRange(0.01,1000000);
    weight_->setDecimals(2);
    weight_->setValue(70);
    weight_->setSuffix(" kg");
    source_=new QComboBox;
    source_->setObjectName("requestSource");
    source_->addItems({"Generate requests automatically","Import requests from CSV"});
    inputs->addWidget(caption("Request source","subtle"),2,0);
    inputs->addWidget(source_,2,1,1,5);
    csv_fields_=new QWidget;
    auto* csvLayout=new QHBoxLayout(csv_fields_);
    csvLayout->setContentsMargins(0,0,0,0);
    csv_path_=new QLineEdit;
    csv_path_->setObjectName("requestCsvPath");
    csv_path_->setPlaceholderText("Select requests.csv");
    auto* csvBrowse=new QPushButton("Browse CSV…");
    csvBrowse->setObjectName("browseRequestCsv");
    csvLayout->addWidget(csv_path_,1);
    csvLayout->addWidget(csvBrowse);
    inputs->addWidget(csv_fields_,3,1,1,5);
    source_status_=caption("","subtle");
    source_status_->setObjectName("requestSourceStatus");
    source_status_->setWordWrap(true);
    source_status_->setToolTip("After editing a source file, select it again to load and validate the new contents.");
    inputs->addWidget(source_status_,4,1,1,5);
    connect(csvBrowse,&QPushButton::clicked,this,[this]{
        const auto file=QFileDialog::getOpenFileName(this,"Import timed requests",csv_path_->text(),"CSV files (*.csv);;All files (*)");
        if(file.isEmpty())return;
        if(file==csv_path_->text())refreshDemandSource();
        else csv_path_->setText(file);
    });
    connect(source_,&QComboBox::currentIndexChanged,this,&MainWindow::refreshDemandSource);
    connect(csv_path_,&QLineEdit::textChanged,this,&MainWindow::refreshDemandSource);
    connect(path_,&QLineEdit::textChanged,this,&MainWindow::refreshDemandSource);
    connect(policy_,&QComboBox::currentIndexChanged,this,&MainWindow::refreshDemandSource);
    connect(count_,&QSpinBox::valueChanged,this,&MainWindow::showDemandSummary);
    connect(horizon_,&QLineEdit::textChanged,this,&MainWindow::showDemandSummary);
    connect(weight_,&QDoubleSpinBox::valueChanged,this,&MainWindow::showDemandSummary);
    inputs->addWidget(caption("Passengers","subtle"),1,0);
    inputs->addWidget(count_,1,1);
    inputs->addWidget(caption("Horizon (s)","subtle"),1,2);
    inputs->addWidget(horizon_,1,3);
    inputs->addWidget(caption("Weight each","subtle"),1,4);
    inputs->addWidget(weight_,1,5);
    tools->addWidget(settings_);
    settings_->hide();
    connect(configure,&QPushButton::toggled,settings_,&QWidget::setVisible);
    layout->addWidget(toolbar);

    auto* controls=new QHBoxLayout;
    auto button=[&](QString text,QString name){
        auto* b=new QPushButton(text);
        b->setObjectName(name);
        controls->addWidget(b);
        return b;
    };
    start_=button("Start run","startButton");
    pause_=button("Pause","pauseButton");
    resume_=button("Resume","resumeButton");
    step_=button("Step","stepButton");
    stop_=button("Stop","stopButton");
    auto* resetButton=button("Reset","resetButton");
    open_report_=button("Open report","openTraceReport");
    open_report_->hide();
    connect(open_report_,&QPushButton::clicked,this,[this]{
        if(trace_window_ && !QDesktopServices::openUrl(QUrl::fromLocalFile(trace_window_->reportPath())))
            showStatus(status_,"Could not open the report in the default browser.",true);
    });
    controls->addStretch();
    controls->addWidget(caption("Playback","subtle"));
    speed_=new QComboBox;
    speed_->setObjectName("playbackSpeed");
    for(double speed:{0.25,1.0,4.0,20.0,200.0})speed_->addItem(QString::number(speed)+"x",speed);
    speed_->setCurrentIndex(local_speed_index_);
    controls->addWidget(speed_);
    layout->addLayout(controls);

    auto* splitter=new QSplitter(Qt::Horizontal);
    splitter->setChildrenCollapsible(false);
    panes_={new PolicyPane("Queue-aware ETD","etdBuilding"),new PolicyPane("Nearest source","nearestBuilding")};
    for(auto* pane:panes_)splitter->addWidget(pane);
    layout->addWidget(splitter,1);
    difference_=caption("","comparisonSummary");
    difference_->setWordWrap(true);
    layout->addWidget(difference_);

    auto* journal=new QWidget;
    journal->setObjectName("journal");
    auto* journalLayout=new QVBoxLayout(journal);
    journalLayout->setContentsMargins(10,5,10,4);
    journalLayout->setSpacing(3);
    auto* journalHeader=new QHBoxLayout;
    journalHeader->addWidget(caption("Activity journal","journalTitle"));
    journalHeader->addStretch();
    journal_policy_=new QComboBox;
    journal_policy_->setObjectName("journalPolicy");
    journal_policy_->addItems({"Queue-aware ETD","Nearest source"});
    journalHeader->addWidget(journal_policy_);
    journalLayout->addLayout(journalHeader);
    events_=new QTreeWidget;
    events_->setObjectName("recentEvents");
    events_->setRootIsDecorated(false);
    events_->setUniformRowHeights(true);
    events_->setAlternatingRowColors(true);
    events_->setHeaderLabels({"Virtual time","Event","Request","Elevator","Floor"});
    events_->header()->setStretchLastSection(false);
    events_->header()->setSectionResizeMode(QHeaderView::Stretch);
    events_->header()->setSectionResizeMode(1,QHeaderView::Interactive);
    events_->setColumnWidth(1,220);
    events_->setFixedHeight(94);
    journalLayout->addWidget(events_);
    layout->addWidget(journal);
    setStyleSheet(QString::fromUtf8(theme));

    connect(journal_policy_,&QComboBox::currentIndexChanged,this,[this]{displayed_records_.reset();activity();});
    connect(start_,&QPushButton::clicked,this,&MainWindow::start);
    connect(resetButton,&QPushButton::clicked,this,&MainWindow::reset);
    connect(pause_,&QPushButton::clicked,this,[this]{const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->pause(g);},Qt::QueuedConnection);});
    connect(resume_,&QPushButton::clicked,this,[this]{const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->resume(g);},Qt::QueuedConnection);});
    connect(step_,&QPushButton::clicked,this,[this]{
        const auto g=generation_;
        if(latest_[0]&&latest_[0]->snapshot->remote){
            pending_remote_step_=latest_[0]->snapshot->sequence;
            resume_->setEnabled(false);
            step_->setEnabled(false);
        }
        QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->step(g);},Qt::QueuedConnection);
    });
    connect(stop_,&QPushButton::clicked,this,[this]{const auto g=generation_;QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->cancel(g);},Qt::QueuedConnection);});
    connect(speed_,&QComboBox::currentIndexChanged,this,[this]{
        local_speed_index_=speed_->currentIndex();
        const auto g=generation_;
        const double speed=speed_->currentData().toDouble();
        QMetaObject::invokeMethod(worker_,[w=worker_,g,speed]{w->setSpeed(g,speed);},Qt::QueuedConnection);
    });
    connect(policy_,&QComboBox::currentIndexChanged,this,[this]{reset();});
    worker_->moveToThread(&thread_);
    connect(&thread_,&QThread::finished,worker_,&QObject::deleteLater);
    connect(worker_,&SimulationWorker::fault,this,[this](quint64 g,const QString& message){
        if(g!=generation_)return;
        finishTrace("Error: "+message);
        showStatus(status_,"Error: "+message,true);
        updateControls(false);
    });
    thread_.start();
    auto* pollTimer=new QTimer(this);
    connect(pollTimer,&QTimer::timeout,this,&MainWindow::poll);
    pollTimer->start(30);
    selectMode();
    refreshDemandSource();
    updateControls(false);
}
MainWindow::~MainWindow(){
    interruptTrace();
    if(trace_window_)trace_window_->finishNow();
    thread_.requestInterruption();
    if(thread_.isRunning()){
        QMetaObject::invokeMethod(worker_,[w=worker_]{w->shutdown();},Qt::BlockingQueuedConnection);
        thread_.quit();
        thread_.wait();
    }
}
void MainWindow::closeEvent(QCloseEvent* event){
    interruptTrace();
    if(trace_window_ && !trace_window_->finalized()){
        event->ignore();
        if(!close_pending_){
            close_pending_=true;
            setEnabled(false);
            connect(trace_window_,&TraceWindow::reportSaved,this,[this]{
                QTimer::singleShot(0,this,[this]{close();});
            });
        }
        return;
    }
    if(trace_window_)trace_window_->hide();
    QMainWindow::closeEvent(event);
}
void MainWindow::finishTrace(const QString& status,std::shared_ptr<const RunResult> result){
    if(!trace_ || !trace_window_)return;
    QJsonObject configuration;
    QJsonArray samples;
    {
        std::lock_guard<std::mutex> lock(trace_->mutex);
        configuration=trace_->configuration;
        samples=trace_->round_trips;
    }
    trace_window_->setConfiguration(configuration);
    trace_window_->finish(status,std::move(result),samples);
    trace_.reset();
}
void MainWindow::interruptTrace(){
    if(!trace_)return;
    // Capture the final registry/evidence before reset invalidates the mailbox generation.
    if(thread_.isRunning()){
        QMetaObject::invokeMethod(worker_,[w=worker_,g=generation_]{w->cancel(g);},Qt::BlockingQueuedConnection);
        poll();
    }
    finishTrace("Interrupted before a terminal simulation result was available");
}
void MainWindow::selectMode(){
    const int mode=policy_->currentIndex();
    const bool remote=isRemoteSelection(mode);
    panes_[0]->setVisible(mode!=1);
    panes_[1]->setVisible(mode==1||mode==2);
    panes_[0]->title->setText(mode==remoteLanSelection?"Remote ETD · ESP32 LAN":remote?"Remote ETD · loopback":"Queue-aware ETD");
    journal_policy_->setVisible(mode==2);
    journal_policy_->setCurrentIndex(mode==1?1:0);
    network_->setVisible(remote);
    lan_->setVisible(mode==remoteLanSelection);
    start_->setText(remote?"Start listening":"Start run");
    const QSignalBlocker block(speed_);
    speed_->setCurrentIndex(remote?speed_->findData(1.0):local_speed_index_);
    speed_->setEnabled(!remote);
    difference_->setText(mode==2?"Independent policy runs · select a policy in the journal":
        mode==remoteLanSelection?"LAN listener · start listening, then connect the provisioned board":
        remote?"Loopback listener · connect the local test peer":"Local allocation");
}
void MainWindow::showDemandSummary(){
    const bool imported=source_->currentIndex()==1;
    scenario_summary_->setVisible(true);
    scenario_summary_->setText(imported ? source_status_->text() :
        (isRemoteSelection(policy_->currentIndex()) ? QString("Generated · %1 passengers").arg(count_->value()) :
         QString("Generated · %1 passengers · %2 s horizon · %3 kg each")
            .arg(count_->value()).arg(horizon_->text()).arg(weight_->value())));
    scenario_summary_->setToolTip(scenario_summary_->text());
}
void MainWindow::refreshDemandSource(){
    const auto revision=++source_revision_;
    const bool import=source_->currentIndex()==1;
    imported_.reset();
    csv_fields_->setVisible(import);
    source_status_->setVisible(import);
    count_->setEnabled(!import);
    horizon_->setEnabled(!import);
    const auto csv=csv_path_->text(), config=path_->text();
    const int selection=policy_->currentIndex();
    source_status_->setText(csv.isEmpty()?"Select a CSV file to validate":"Validating CSV…");
    showDemandSummary();
    updateStartButton();
    if(!import || csv.isEmpty())return;
    QTimer::singleShot(150,this,[this,csv,config,selection,revision]{
        if(revision!=source_revision_)return;
        QMetaObject::invokeMethod(worker_,[this,csv,config,selection,revision]{
            auto checked=prepareGuiImport(config,csv,selection);
            QMetaObject::invokeMethod(this,[this,revision,checked=std::move(checked)]{
                if(revision!=source_revision_)return;
                if(const auto* error=std::get_if<Error>(&checked))
                    source_status_->setText("CSV validation failed · "+QString::fromStdString(error->message));
                else {
                    imported_=std::get<GuiImport>(checked);
                    source_status_->setText(QString("Imported CSV · %1 validated requests").arg(imported_->originals.size()));
                }
                showDemandSummary();
                updateStartButton();
            },Qt::QueuedConnection);
        },Qt::QueuedConnection);
    });
}
void MainWindow::updateStartButton(){
    start_->setEnabled(!active_ && !close_pending_ && (!trace_window_ || trace_window_->finalized()) &&
                       (source_->currentIndex()==0 || imported_));
}
void MainWindow::updateControls(bool active){
    active_=active;
    const int selection=policy_->currentIndex();
    updateStartButton();
    pause_->setEnabled(active);
    resume_->setEnabled(active);
    step_->setEnabled(active);
    stop_->setEnabled(active);
    policy_->setEnabled(!active);
    settings_->setEnabled(!active);
    remote_port_->setEnabled(!active&&isRemoteSelection(selection));
    private_ipv4_->setEnabled(!active&&selection==remoteLanSelection);
    trace_toggle_->setEnabled(!active&&selection==remoteLanSelection);
}
void MainWindow::clearDisplay(){
    pending_remote_step_.reset();
    ++generation_;
    open_report_->hide();
    mailbox_->reset(generation_);
    latest_={};
    for(auto* pane:panes_)pane->clear();
    displayed_records_.reset();
    events_->clear();
}
void MainWindow::start(){
    interruptTrace();
    clearDisplay();
    selectMode();
    showStatus(status_,"Preparing run…");
    updateControls(true);
    const auto g=generation_;
    const auto path=path_->text(),horizon=horizon_->text(),address=private_ipv4_->text().trimmed();
    const auto imported=imported_;
    const auto count=imported ? imported->originals.size() : static_cast<std::uint64_t>(count_->value());
    const double weight=weight_->value(),speed=speed_->currentData().toDouble();
    const int policy=policy_->currentIndex();
    auto port=static_cast<std::uint16_t>(remote_port_->value());
    if(policy==remoteLanSelection && trace_toggle_->isChecked()){
        if(trace_window_)delete trace_window_.data();
        open_report_->hide();
        trace_=std::make_shared<GuiTraceEvidence>();
        trace_->session="TE1_"+QUuid::createUuid().toString(QUuid::Id128);
        QJsonObject scenario{{"count",int(count)},{"request_source",imported?"imported_csv":"generated"},{"passenger_weight_kg",weight}};
        if(!imported)scenario["horizon_s"]=horizon;
        trace_window_=new TraceWindow(trace_->session,address,port,{},scenario,this);
        connect(trace_window_,&TraceWindow::reportSaved,this,[this,g](const QString& file){
            open_report_->setVisible(g==generation_ && !file.isEmpty());
            updateStartButton();
        });
        if(!port)port=trace_window_->boundPort();
        trace_window_->show();
    }
    QMetaObject::invokeMethod(worker_,[w=worker_,g,path,count,horizon,weight,policy,speed,port,address,trace=trace_,imported]{
        w->start(g,path,count,horizon,weight,policy,port,address,trace,imported);
        w->setSpeed(g,speed);
    },Qt::QueuedConnection);
}
void MainWindow::reset(){
    interruptTrace();
    clearDisplay();
    selectMode();
    showStatus(status_,"Ready");
    updateControls(false);
    const auto g=generation_;
    QMetaObject::invokeMethod(worker_,[w=worker_,g]{w->reset(g);},Qt::QueuedConnection);
}
void MainWindow::poll(){
    auto frames=mailbox_->take();
    bool changed=false;
    for(std::size_t i=0;i<frames.size();++i){
        if(!frames[i]||frames[i]->generation!=generation_||(latest_[i]&&frames[i]->serial<=latest_[i]->serial))continue;
        latest_[i]=std::move(frames[i]);
        changed=true;
        const auto& frame=*latest_[i];
        const auto& s=*frame.snapshot;
        panes_[i]->present(frame);
        if(s.remote){
            if(i==0 && s.terminal)
                finishTrace(QString::fromStdString(s.status),frame.terminal_result);
            const QString addr=policy_->currentIndex()==remoteLanSelection?private_ipv4_->text().trimmed():"127.0.0.1";
            difference_->setText(QString("%1  ·  TCP %2:%3  ·  Live 1x  ·  %4")
                .arg(policy_->currentIndex()==remoteLanSelection?"LAN peer":"Loopback peer",addr)
                .arg(s.remote_port).arg(QString::fromStdString(s.status)));
            if(!s.terminal){
                pause_->setEnabled(!s.paused);
                resume_->setEnabled(s.paused&&!s.pause_pending);
                step_->setEnabled(s.paused&&!s.pause_pending);
                if(pending_remote_step_){
                    if(s.sequence>*pending_remote_step_&&s.paused&&!s.pause_pending)pending_remote_step_.reset();
                    else{resume_->setEnabled(false);step_->setEnabled(false);}
                }
            }
        }
    }
    if(!changed)return;
    activity();
    bool terminal=true,attention=false,canPause=false,canResume=false;
    QStringList statuses;
    for(std::size_t i=0;i<latest_.size();++i){
        if(panes_[i]->isHidden())continue;
        if(!latest_[i]){terminal=false;continue;}
        const auto& s=*latest_[i]->snapshot;
        terminal&=s.terminal;
        canPause|=!s.terminal&&!s.paused;
        canResume|=!s.terminal&&s.paused;
        attention|=s.terminal&&s.status!="Completed";
        QString message=QString::fromStdString(s.status);
        if(!s.reason.empty())message+=" · "+QString::fromStdString(s.reason);
        statuses<<message;
    }
    statuses.removeDuplicates();
    showStatus(status_,statuses.join(" / "),attention);
    if(!isRemoteSelection(policy_->currentIndex())){
        pause_->setEnabled(canPause);
        resume_->setEnabled(canResume);
    }
    if(terminal)updateControls(false);
    if(latest_[0]&&latest_[1]&&latest_[0]->snapshot->evaluation.total_s&&latest_[1]->snapshot->evaluation.total_s){
        const double a=*latest_[0]->snapshot->evaluation.total_s,b=*latest_[1]->snapshot->evaluation.total_s;
        difference_->setText("Complete cohort   ·   Nearest source − ETD   "+seconds(b-a));
    }
}
void MainWindow::activity(){
    const auto s=latest(static_cast<std::size_t>(journal_policy_->currentIndex()));
    if(!s || displayed_records_==s->journal_size)return;
    displayed_records_=s->journal_size;
    events_->setUpdatesEnabled(false);
    events_->clear();
    for(auto it=s->recent_events.rbegin();it!=s->recent_events.rend();++it){
        const auto& e=*it;
        auto* row=new QTreeWidgetItem(events_,{seconds(e.occurred_s),eventName(e.kind),
            QString::fromStdString(e.attempt_id),QString::fromStdString(e.elevator_id),
            e.physical_id?QString::number(e.floor):QString()});
        if(e.kind==EventKind::response_received||e.kind==EventKind::remote_response_received||
           e.kind==EventKind::destination_complete)row->setForeground(1,QColor("#80e0c1"));
        if(e.kind==EventKind::pickup_failed||e.kind==EventKind::run_incomplete)
            row->setForeground(1,QColor("#ffb383"));
    }
    events_->setUpdatesEnabled(true);
}
} // namespace smartelevator
