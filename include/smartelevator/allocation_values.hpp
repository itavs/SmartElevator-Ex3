#pragma once
#include "domain.hpp"

namespace smartelevator {
// Request's external meaning in the 8A binary64 supported domain; no millisecond grid.
// Task 7 Request remains an exact generated millisecond representation.
struct OnlineRequest { std::string request_id; double time_s; Floor src, dst; };
struct Response { std::string request_id, elevator_id; };
struct ElevatorState {
    std::string elevator_id;
    double time_s;
    Floor floor;
    std::vector<Floor> queue;
    std::optional<std::uint64_t> persons;
    std::optional<double> load_kg;
};
bool byteLess(const std::string&, const std::string&);
bool validUtf8Text(const std::string&);
bool validFloorSet(const Floors&);
bool floorSubset(const Floors&, const Floors&);
Result<void> validateConfiguration(const SimulationConfig&);
Result<void> validateRequest(const OnlineRequest&, const SimulationConfig&);
Result<OnlineRequest> allocationView(const Request&);
// Numeric estimators return predictions, never physical events.
Result<double> travelTime(double distance, double speed, double acceleration);
Result<double> expectedService(BoardingTime);
} // namespace smartelevator
