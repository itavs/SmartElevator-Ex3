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
    bool remote=false,pause_pending=false;
    std::uint16_t remote_port=0;
    double setup_elapsed_s=0,communication_delay_s=0;
    std::string allocation_status;
};
} // namespace smartelevator
