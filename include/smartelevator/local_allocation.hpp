#pragma once
#include "allocation_engine.hpp"

namespace smartelevator {
// PC-local synchronous endpoint. This is not a simulated latency or remote readiness policy.
class LocalAllocationAdapter {
public:
    LocalAllocationAdapter(AllocationPolicy policy, CoreLimits limits): core_(policy,limits) {}
    Result<void> configure(const SimulationConfig& config) {return core_.initialize(config);}
    Result<bool> isReady() const {return core_.ready();}
    // Caller remains responsible for the P-02 fresh post-plan observation profile.
    Result<void> observe(const ElevatorState& state) {return core_.observe(state);}
    Result<void> submit(const OnlineRequest& released_request);
    Result<std::optional<Response>> poll();
private:
    AllocationEngine core_;
    std::optional<Response> pending_;
};
} // namespace smartelevator
