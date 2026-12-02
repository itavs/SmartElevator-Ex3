#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace smartelevator {
enum class ErrorCode { invalid_input, unsupported_domain, resource_limit, infeasible, io, not_ready, conflict, session_fault, numeric };
struct Error { ErrorCode code; std::string message; };
template<class T> struct ResultStorage { using type = std::variant<T, Error>; };
template<> struct ResultStorage<void> { using type = std::variant<std::monostate, Error>; };
template<class T> using Result = typename ResultStorage<T>::type;
using Floor = std::int64_t;
struct Floors {
    bool range = false;
    Floor min = 0, max = 0;
    std::vector<Floor> values;
    bool contains(Floor f) const {
        return range ? min <= f && f <= max : std::binary_search(values.begin(), values.end(), f);
    }
    // Configuration validation guarantees a representable, nonzero cardinality.
    std::uint64_t size() const {
        return range ? std::uint64_t(max) - std::uint64_t(min) + 1 : values.size();
    }
    Floor at(std::uint64_t i) const;
};
struct BoardingTime { double mean, std, min; };
struct ElevatorSpec {
    std::string id;
    Floors floors;
    Floor initial_floor;
    double max_weight_kg;
    std::uint64_t max_persons;
    double door_open_s, door_close_s, max_speed_floors_per_s, acceleration_floors_per_s2;
    BoardingTime boarding_time_s;
};
struct BuildingMetadata {
    std::optional<std::string> building_type, timezone, notes;
    std::optional<Floor> lobby_floor;
    std::optional<std::uint64_t> occupants;
};
struct BuildingConfig {
    std::string name;
    std::optional<std::string> address;
    Floors floors;
    std::optional<BuildingMetadata> metadata;
    std::vector<ElevatorSpec> elevators;
};
struct SimulationConfig {
    // Canonical exact signed decimal integer; never a floating-point seed.
    std::string seed;
    BuildingConfig building;
};
struct Request {
    std::string request_id;
    // Exact internal representation for this generator's time_s (milliseconds).
    std::uint64_t time_ms;
    Floor src, dst;
};
} // namespace smartelevator
