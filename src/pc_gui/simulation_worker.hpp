#pragma once
#include "smartelevator/presentation_mailbox.hpp"
#include "smartelevator/run_coordinator.hpp"
#include <QObject>
#include <QElapsedTimer>
#include <QTimer>
#include <QJsonObject>
#include <QJsonArray>
#include <mutex>
#include <cfenv>

namespace smartelevator {
constexpr int remoteLoopbackSelection = 3;
constexpr int remoteLanSelection = 4;
constexpr bool isRemoteSelection(int selection) {
    return selection == remoteLoopbackSelection || selection == remoteLanSelection;
}

// Both local comparison channels use this immutable, PC-only input snapshot.
struct GuiImportedDemand {
    std::string config_json;
    SimulationConfig config;
    std::vector<Request> originals;
};
using GuiImport = std::shared_ptr<const GuiImportedDemand>;
Result<GuiImport> prepareGuiImport(const QString& configPath,const QString& requestPath,int selection);

// Owned by one GUI run. Transport diagnostics never enter simulator or allocator state.
struct GuiTraceEvidence {
    QString session;
    std::mutex mutex;
    QJsonObject configuration;
    QJsonArray round_trips;
};

class SimulationWorker final:public QObject {
    Q_OBJECT
public:
    explicit SimulationWorker(std::shared_ptr<PresentationMailbox> mailbox):mailbox_(std::move(mailbox)){numeric_environment_valid_=std::fegetenv(&numeric_environment_)==0;}
    void start(std::uint64_t generation,QString path,std::uint64_t count,QString horizon,double weight,int selection,std::uint16_t remote_port=3333,QString private_ipv4={},std::shared_ptr<GuiTraceEvidence> trace={},GuiImport imported={});
    void pause(std::uint64_t);
    void resume(std::uint64_t);
    void step(std::uint64_t);
    void cancel(std::uint64_t);
    void reset(std::uint64_t);
    void setSpeed(std::uint64_t,double);
    void shutdown();
signals:
    void fault(quint64 generation,QString message);
private:
    void tick();
    void publish(std::size_t);
    void fail(const std::string&);
    void anchor();
    std::shared_ptr<PresentationMailbox> mailbox_;
    std::array<std::unique_ptr<RunSession>,2> sessions_;
    std::array<std::shared_ptr<const GuiSnapshot>,2> terminal_snapshots_;
    std::array<std::shared_ptr<const RunResult>,2> terminal_results_;
    std::array<double,2> cursor_{},anchor_{};
    std::array<std::uint64_t,2> serial_{};
    std::uint64_t generation_=0;
    double speed_=20;
    QElapsedTimer elapsed_;
    QTimer* timer_=nullptr;
    std::fenv_t numeric_environment_{};
    bool numeric_environment_valid_=false;
};
} // namespace smartelevator
