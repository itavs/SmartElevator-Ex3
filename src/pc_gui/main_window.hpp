#pragma once
#include "building_view.hpp"
#include "simulation_worker.hpp"
#include <QMainWindow>
#include <QThread>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QCheckBox>
#include <QPointer>

namespace smartelevator {
class PolicyPane;
class TraceWindow;
class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent=nullptr);
    ~MainWindow() override;
    void closeEvent(QCloseEvent* event) override;
    std::shared_ptr<const GuiSnapshot> latest(std::size_t channel) const {return channel<2&&latest_[channel]?latest_[channel]->snapshot:nullptr;}
    std::shared_ptr<const RunResult> completedResult(std::size_t channel) const {return channel<2&&latest_[channel]?latest_[channel]->terminal_result:nullptr;}
private:
    void start();
    void reset();
    void poll();
    void updateControls(bool active);
    void selectMode();
    void clearDisplay();
    void refreshDemandSource();
    void showDemandSummary();
    void updateStartButton();
    void activity();
    void interruptTrace();
    void finishTrace(const QString& status, std::shared_ptr<const RunResult> result={});
    std::shared_ptr<GuiTraceEvidence> trace_;
    QPointer<TraceWindow> trace_window_;
    bool close_pending_ = false;
    QCheckBox* trace_toggle_;
    QPushButton* open_report_;
    std::shared_ptr<PresentationMailbox> mailbox_=std::make_shared<PresentationMailbox>();
    std::array<std::optional<PresentationFrame>,2> latest_;
    std::uint64_t generation_=0;
    std::optional<std::uint64_t> pending_remote_step_;
    std::optional<std::size_t> displayed_records_;
    int local_speed_index_=3;
    bool active_=false;
    quint64 source_revision_=0;
    GuiImport imported_;
    QThread thread_;
    SimulationWorker* worker_;
    QLineEdit *path_,*horizon_,*private_ipv4_,*csv_path_;
    QSpinBox *count_,*remote_port_;
    QDoubleSpinBox* weight_;
    QComboBox *policy_,*speed_,*journal_policy_,*source_;
    QPushButton *start_,*pause_,*resume_,*step_,*stop_;
    QWidget *network_,*lan_,*settings_,*csv_fields_;
    QLabel *status_,*difference_,*source_status_,*scenario_summary_;
    QTreeWidget* events_;
    std::array<PolicyPane*,2> panes_;
};
} // namespace smartelevator
