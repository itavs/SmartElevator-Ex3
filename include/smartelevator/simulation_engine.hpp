#pragma once
#include "simulation_values.hpp"
#include <map>
#include <set>

namespace smartelevator {
enum class PhysicalPhase { idle, ready, moving, opening, service_begin, entering, exiting, closing };
struct ServiceVisit {
    std::size_t trip;
    OnlineRequest request;
    bool pickup;
    double weight_kg, service_s;
};
struct StopPlan {std::string elevator_id;std::uint64_t revision;std::vector<ServiceVisit> work;};
struct PhysicalView {double position;PhysicalPhase phase;std::size_t onboard;double load_kg;bool entry_reserved;};
class SimulationEngine {
public:
    Result<void> initialize(const SimulationConfig&,const RunSettings&);
    Result<StopPlan> plan(const std::string&) const;
    Result<void> accept(const StopPlan&);
    std::optional<double> nextEventTime() const;
    Result<void> advanceTo(double); // Never skips an unprocessed physical fact.
    Result<RecordedEvent> step();
    Result<ElevatorState> observe(const std::string&) const;
    Result<PhysicalView> physical(const std::string&) const;
    bool canBoard(const std::string&,double weight) const;
    std::uint64_t capacityEpoch(const std::string&) const;
    double now() const {return now_;}
private:
    struct Car {
        Floor rest_floor=0, leg_from=0;
        PhysicalPhase phase=PhysicalPhase::idle;
        double due=0, leg_start=0, leg_duration=0, accel_time=0, cruise_time=0, peak_speed=0, load=0;
        std::uint64_t revision=0, capacity_epoch=0;
        std::vector<ServiceVisit> work;
        std::map<std::string,ServiceVisit> onboard;
    };
    std::optional<std::size_t> index(const std::string&) const;
    double position(std::size_t) const;
    SimulationConfig config_;
    RunSettings settings_{1};
    std::vector<Car> cars_;
    std::set<std::string> accepted_attempts_;
    double now_=0;
    std::uint64_t physical_id_=0;
    bool initialized_=false;
};
class ServiceScheduler {
public:
    // Append exactly one ordinary source/destination pair; never changes active work.
    static Result<StopPlan> append(const StopPlan&,std::size_t trip,const OnlineRequest&,double weight,double service);
};
} // namespace smartelevator
