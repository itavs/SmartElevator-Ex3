#pragma once
#include "allocation_trace.hpp"
#include <map>

namespace smartelevator {
enum class AllocationPolicy { estimated_destination, nearest_source };
// Explicit internal admission budgets, not scenario length or external JSON fields.
struct CoreLimits {
    std::size_t elevators, queue_entries, history_entries, text_bytes, floor_entries;
};
struct PredictionStatus {
    bool observed, refreshed, shadow_pending, occupancy_unknown;
    std::size_t queue_entries;
    double capture_time_s, nominal_reference_s;
    bool motion_unknown=true, door_phase_unknown=true, anonymous_service_unknown=false;
};
class AllocationEngine {
public:
    AllocationEngine(AllocationPolicy policy, CoreLimits limits, AllocationTrace* trace=nullptr)
        : policy_(policy),limits_(limits),trace_(trace) {}
    AllocationEngine(const AllocationEngine&)=delete;
    AllocationEngine& operator=(const AllocationEngine&)=delete;
    Result<void> initialize(const SimulationConfig&);
    // Caller must supply only fresh, complete, ordered, single-delivery observations
    // under P-02. Fields alone cannot establish post-plan capture or detect replay.
    Result<void> observe(const ElevatorState&);
    Result<Response> allocate(const OnlineRequest& released_request);
    bool ready() const {return initialized_&&!faulted_;}
    bool faulted() const {return faulted_;}
    std::size_t historySize() const {return history_.size();}
    Result<PredictionStatus> inspect(const std::string& elevator_id) const;
private:
    struct Record {OnlineRequest request;std::optional<Response> response;};
    struct Car {
        ElevatorState state;
        bool observed=false,refreshed=false;
        double service=0;
        const Record* shadow=nullptr;
    };
    Result<double> score(std::size_t,const OnlineRequest&) const;
    std::optional<std::size_t> index(const std::string&) const;
    const AllocationPolicy policy_;
    const CoreLimits limits_;
    AllocationTrace* const trace_;
    bool initialized_=false,faulted_=false;
    SimulationConfig config_;
    std::vector<Car> cars_;
    std::map<std::string,Record> history_;
    std::size_t queue_entries_=0,text_bytes_=0;
    double nominal_reference_=0;
};
} // namespace smartelevator
