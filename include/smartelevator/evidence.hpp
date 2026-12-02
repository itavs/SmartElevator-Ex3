#pragma once
#include "simulation_values.hpp"
#include <map>

namespace smartelevator {
class EventJournal {
public:
    explicit EventJournal(std::size_t limit): limit_(limit) {}
    Result<void> record(const RecordedEvent&);
    Result<std::vector<RecordedEvent>> observedThrough(double cutoff_s) const;
    const std::vector<RecordedEvent>& records() const {return records_;}
private:
    std::size_t limit_;
    std::uint64_t last_physical_=0;
    double last_observed_=0;
    std::vector<RecordedEvent> records_;
};
class TripRegistry {
public:
    Result<void> initialize(const std::vector<Request>&,const SimulationConfig&,const RunSettings&);
    Result<void> addAttempt(OnlineRequest,std::size_t trip,std::size_t limit);
    Result<void> release(const std::string&);
    Result<void> assign(const Response&);
    Result<void> apply(const RecordedEvent& recorded_physical_fact);
    void markInfeasible(std::size_t trip) {trips_.at(trip).infeasible=true;}
    const std::vector<PassengerTrip>& trips() const {return trips_;}
    const std::map<std::string,RequestAttempt>& attempts() const {return attempts_;}
private:
    std::vector<PassengerTrip> trips_;
    std::map<std::string,RequestAttempt> attempts_;
    std::uint64_t last_physical_=0;
    bool initialized_=false;
};
class Evaluator {
public:
    static Result<Evaluation> evaluate(const TripRegistry&,const EventJournal&,double cutoff_s,bool evidence_intact=true);
};
} // namespace smartelevator
