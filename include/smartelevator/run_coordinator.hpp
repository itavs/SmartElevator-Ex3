#pragma once
#include "evidence.hpp"
#include "allocation_endpoint.hpp"
#include "scenario_source.hpp"
#include "simulation_engine.hpp"
#include "gui_snapshot.hpp"
#include <memory>

namespace smartelevator {
enum class RunOutcome { completed, cutoff, quiescent, failed, cancelled };
struct RunResult {
    explicit RunResult(std::size_t evidence_limit): journal(evidence_limit) {}
    RunOutcome outcome=RunOutcome::failed;
    std::string reason;
    double finished_s=0;
    TripRegistry registry;
    EventJournal journal;
    Evaluation evaluation;
    // Retains a received final choice if recording/planning/refresh fails before completion.
    std::optional<Response> pending_response;
    std::vector<ElevatorState> final_states;
    bool remote=false;
    double setup_elapsed_s=0,communication_delay_s=0;
    double paused_maintenance_s=0;
    // Private receipt evidence can outlive cutoff/cancel without applying the choice.
    std::optional<double> pending_response_monotonic_s,pending_response_virtual_s;
};
class RunCoordinator {
public:
    static Result<RunResult> run(const SimulationConfig&,const std::vector<Request>& originals,
                                 const RunSettings&,AllocationPolicy);
};
class RunSession {
public:
    static Result<std::unique_ptr<RunSession>> prepare(const SimulationConfig&,const std::vector<Request>&,const RunSettings&,AllocationPolicy);
    static Result<std::unique_ptr<RunSession>> prepareRemote(std::string complete_json,const std::vector<Request>&,const RunSettings&,std::unique_ptr<AllocationEndpoint>);
    ~RunSession();
    RunSession(const RunSession&)=delete;
    RunSession& operator=(const RunSession&)=delete;
    void pause();
    void resume();
    Result<void> advance(); // Running only: one complete coordinator action.
    Result<void> singleStep(); // Paused only: same action, remains paused.
    Result<void> maintenance(); // Remote paused session I/O only; never advances physics/time.
    Result<void> cancel();
    bool terminal() const;
    bool paused() const;
    bool remote() const;
    double now() const;
    std::uint64_t sequence() const;
    std::optional<double> nextActionTime() const;
    Result<GuiSnapshot> snapshot() const;
    const RunResult* finalResult() const;
    Result<RunResult> takeResult();
private:
    struct State;
    explicit RunSession(std::unique_ptr<State>);
    Result<void> perform(bool maintenance=false);
    std::unique_ptr<State> state_;
};
} // namespace smartelevator
