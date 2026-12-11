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
#include <QTableWidget>
#include <QPlainTextEdit>

namespace smartelevator {
class MainWindow final:public QMainWindow {
public:
    explicit MainWindow(QWidget* parent=nullptr);
    ~MainWindow() override;
    std::shared_ptr<const GuiSnapshot> latest(std::size_t channel) const {return channel<2&&latest_[channel]?latest_[channel]->snapshot:nullptr;}
    std::shared_ptr<const RunResult> completedResult(std::size_t channel) const {return channel<2&&latest_[channel]?latest_[channel]->terminal_result:nullptr;}
private:
    void start();
    void reset();
    void poll();
    void updateControls(bool active);
    void activity();
    std::shared_ptr<PresentationMailbox> mailbox_=std::make_shared<PresentationMailbox>();
    std::array<std::optional<PresentationFrame>,2> latest_;
    std::uint64_t generation_=0;
    std::optional<std::uint64_t> pending_remote_step_;
    QThread thread_;
    SimulationWorker* worker_;
    QLineEdit *path_,*horizon_;
    QSpinBox* count_;
    QSpinBox* remote_port_;
    QLineEdit* private_ipv4_;
    QDoubleSpinBox* weight_;
    QComboBox *policy_,*speed_;
    QPushButton *start_,*pause_,*resume_,*step_,*stop_;
    QLabel *status_,*difference_;
    QTableWidget* metrics_;
    QPlainTextEdit* events_;
    BuildingView *etd_,*nearest_;
};
} // namespace smartelevator
