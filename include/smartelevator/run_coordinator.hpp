#pragma once
#include "evidence.hpp"
#include "local_allocation.hpp"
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
};
class RunCoordinator {
public:
    static Result<RunResult> run(const SimulationConfig&,const std::vector<Request>& originals,
                                 const RunSettings&,AllocationPolicy);
};
class RunSession {
public:
    static Result<std::unique_ptr<RunSession>> prepare(const SimulationConfig&,const std::vector<Request>&,const RunSettings&,AllocationPolicy);
    ~RunSession();
    RunSession(const RunSession&)=delete;
    RunSession& operator=(const RunSession&)=delete;
    void pause();
    void resume();
    Result<void> advance(); // Running only: one complete coordinator action.
    Result<void> singleStep(); // Paused only: same action, remains paused.
    Result<void> cancel();
    bool terminal() const;
    bool paused() const;
    double now() const;
    std::uint64_t sequence() const;
    std::optional<double> nextActionTime() const;
    Result<GuiSnapshot> snapshot() const;
    const RunResult* finalResult() const;
    Result<RunResult> takeResult();
private:
    struct State;
    explicit RunSession(std::unique_ptr<State>);
    Result<void> perform();
    std::unique_ptr<State> state_;
};
} // namespace smartelevator
