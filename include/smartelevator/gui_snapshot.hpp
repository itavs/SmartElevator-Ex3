#pragma once
#include "simulation_engine.hpp"

namespace smartelevator {
// Owned presentation values; never an allocator message or a borrowed journal view.
struct GuiSnapshot {
    std::uint64_t sequence;
    double virtual_time_s;
    std::optional<double> next_boundary_s;
    bool paused, terminal;
    std::string status, reason, building_name;
    Floor min_floor,max_floor;
    std::vector<Floor> floor_labels;
    std::vector<ElevatorDisplay> elevators;
    Evaluation evaluation;
    std::size_t released_originals, attempts, failed_attempts, pending_retries, actual_stops;
    std::vector<RecordedEvent> recent_events;
};
} // namespace smartelevator
