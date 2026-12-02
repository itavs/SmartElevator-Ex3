#pragma once
#include "evidence.hpp"
#include "local_allocation.hpp"
#include "scenario_source.hpp"
#include "simulation_engine.hpp"

namespace smartelevator {
enum class RunOutcome { completed, cutoff, quiescent, failed };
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
} // namespace smartelevator
