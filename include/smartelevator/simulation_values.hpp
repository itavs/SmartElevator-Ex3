#pragma once
#include "allocation_values.hpp"
#include <cstddef>
#include <limits>

namespace smartelevator {
// Internal PC run settings, never additions to SimulationConfig.
struct RunSettings {
    double passenger_weight_kg;
    std::size_t max_events=1000000, max_attempts=100000, max_stops=200000;
    double max_time_s=1e9;
    std::optional<double> cutoff_s=std::nullopt;
};
Result<void> validateRunSettings(const RunSettings&);
Result<double> addTime(double now,double duration,double maximum);
Result<double> serviceLatent(const std::string& seed,const std::string& original_id);
Result<double> serviceDuration(double latent,BoardingTime parameters);

enum class EventKind {
    request_created, request_released, allocation_computed, response_received, plan_accepted,
    motion_started, actual_stop, doors_open, pickup, boarding_complete,
    destination_complete, physical_exit, pickup_failed, doors_closed,
    infeasible_trip, run_incomplete,
    // PC receipt/provenance only: exact remote computation time is unknown.
    remote_response_received
};
// Internal evidence only; these names are NOT output.csv event values.
struct RecordedEvent {
    EventKind kind;
    double occurred_s, observed_s;
    std::uint64_t physical_id=0; // zero denotes PC orchestration evidence
    std::optional<std::size_t> trip;
    std::string attempt_id, elevator_id;
    Floor floor=0;
};
enum class AttemptStage { pending, released, assigned, entering, onboard, completed, exited, failed };
struct RequestAttempt {
    OnlineRequest request;
    std::size_t trip;
    AttemptStage stage=AttemptStage::pending;
    std::optional<std::string> elevator;
};
struct PassengerTrip {
    Request original; // exact creation timestamp retained, even when seconds are approximated
    double weight_kg, latent;
    std::optional<double> destination_s, exit_s;
    bool infeasible=false;
};
struct Evaluation {
    std::size_t originals=0, completed=0, infeasible=0;
    double partial_sum_s=0;
    std::optional<double> total_s; // absent unless EVERY original destination is observed
};
} // namespace smartelevator
