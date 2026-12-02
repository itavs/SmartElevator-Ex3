#include "smartelevator/evidence.hpp"
#include <cmath>
#include <new>

namespace smartelevator {
Result<void> EventJournal::record(const RecordedEvent& e) {
    const bool physical=e.kind>=EventKind::motion_started&&e.kind<=EventKind::doors_closed;
    if(physical!=(e.physical_id!=0)||(physical&&(!e.trip||e.attempt_id.empty()||e.elevator_id.empty())))
        return Error{ErrorCode::invalid_input,"Evidence source does not match its physical/orchestration kind"};
    if(!std::isfinite(e.occurred_s)||!std::isfinite(e.observed_s)||e.occurred_s<0||e.observed_s<e.occurred_s||e.observed_s<last_observed_)
        return Error{ErrorCode::invalid_input,"Evidence time is invalid or regressed"};
    if(e.physical_id&&e.physical_id!=last_physical_+1)return Error{ErrorCode::conflict,"Duplicate or missing physical evidence"};
    if(records_.size()>=limit_)return Error{ErrorCode::resource_limit,"Evidence capacity exhausted; stop the run"};
    try {records_.push_back(e);}catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Evidence storage failed; stop the run"};}
    if(e.physical_id)last_physical_=e.physical_id;
    last_observed_=e.observed_s;
    return std::monostate{};
}
Result<std::vector<RecordedEvent>> EventJournal::observedThrough(double cutoff) const {
    if(!std::isfinite(cutoff)||cutoff<0)return Error{ErrorCode::invalid_input,"Invalid evidence cutoff"};
    try {
        std::vector<RecordedEvent> view;
        for(const auto& e:records_)if(e.observed_s<=cutoff&&e.occurred_s<=cutoff)view.push_back(e);
        return view;
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Evidence view allocation failed"};}
}
Result<void> TripRegistry::initialize(const std::vector<Request>& originals,const SimulationConfig& config,const RunSettings& settings) {
    if(initialized_)return Error{ErrorCode::conflict,"Registry already initialized"};
    auto validation=validateRunSettings(settings);if(auto* e=std::get_if<Error>(&validation))return *e;
    try {
        std::vector<PassengerTrip> trips;
        for(const auto& r:originals){
            auto z=serviceLatent(config.seed,r.request_id);if(auto* e=std::get_if<Error>(&z))return *e;
            trips.push_back({r,settings.passenger_weight_kg,std::get<double>(z),std::nullopt,std::nullopt,false});
        }
        trips_=std::move(trips);initialized_=true;return std::monostate{};
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Registry storage failed"};}
}
Result<void> TripRegistry::addAttempt(OnlineRequest r,std::size_t trip,std::size_t limit) {
    if(trip>=trips_.size())return Error{ErrorCode::invalid_input,"Unknown original passenger"};
    if(attempts_.count(r.request_id))return Error{ErrorCode::conflict,"Attempt ID is already reserved"};
    if(attempts_.size()>=limit)return Error{ErrorCode::resource_limit,"Explicit attempt resource guard exhausted"};
    const auto& original=trips_[trip].original;
    if(r.src!=original.src||r.dst!=original.dst||!std::isfinite(r.time_s)||r.time_s<static_cast<double>(original.time_ms)/1000.0)
        return Error{ErrorCode::invalid_input,"Attempt changed original endpoints or precedes original call"};
    try {auto id=r.request_id;attempts_.emplace(std::move(id),RequestAttempt{std::move(r),trip,AttemptStage::pending,std::nullopt});}
    catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Attempt storage failed"};}
    return std::monostate{};
}
Result<void> TripRegistry::release(const std::string& id) {
    auto i=attempts_.find(id);if(i==attempts_.end()||i->second.stage!=AttemptStage::pending)return Error{ErrorCode::conflict,"Attempt cannot be released"};
    i->second.stage=AttemptStage::released;return std::monostate{};
}
Result<void> TripRegistry::assign(const Response& response) {
    auto i=attempts_.find(response.request_id);
    if(i==attempts_.end())return Error{ErrorCode::invalid_input,"Unknown allocation attempt"};
    auto& a=i->second;
    if(a.elevator)return *a.elevator==response.elevator_id?Result<void>{std::monostate{}}:Result<void>{Error{ErrorCode::conflict,"Final allocation cannot change"}};
    if(a.stage!=AttemptStage::released)return Error{ErrorCode::conflict,"Allocation precedes release"};
    a.elevator=response.elevator_id;a.stage=AttemptStage::assigned;return std::monostate{};
}
Result<void> TripRegistry::apply(const RecordedEvent& e) {
    if(!e.physical_id||e.physical_id!=last_physical_+1)return Error{ErrorCode::conflict,"Physical event was applied twice or out of order"};
    if(e.kind!=EventKind::pickup&&e.kind!=EventKind::boarding_complete&&e.kind!=EventKind::destination_complete&&e.kind!=EventKind::physical_exit&&e.kind!=EventKind::pickup_failed){last_physical_=e.physical_id;return std::monostate{};}
    auto i=attempts_.find(e.attempt_id);
    if(i==attempts_.end()||!e.trip||i->second.trip!=*e.trip||!i->second.elevator||*i->second.elevator!=e.elevator_id)
        return Error{ErrorCode::conflict,"Physical lifecycle does not match assigned attempt"};
    auto& a=i->second;auto& trip=trips_[a.trip];
    AttemptStage expected=AttemptStage::assigned,next=AttemptStage::entering;
    if(e.kind==EventKind::boarding_complete){expected=AttemptStage::entering;next=AttemptStage::onboard;}
    if(e.kind==EventKind::destination_complete){expected=AttemptStage::onboard;next=AttemptStage::completed;}
    if(e.kind==EventKind::physical_exit){expected=AttemptStage::completed;next=AttemptStage::exited;}
    if(e.kind==EventKind::pickup_failed)next=AttemptStage::failed;
    if(a.stage!=expected)return Error{ErrorCode::conflict,"Invalid passenger lifecycle transition"};
    if(e.kind==EventKind::destination_complete)trip.destination_s=e.occurred_s;
    if(e.kind==EventKind::physical_exit)trip.exit_s=e.occurred_s;
    a.stage=next;last_physical_=e.physical_id;return std::monostate{};
}
Result<Evaluation> Evaluator::evaluate(const TripRegistry& registry,const EventJournal& journal,double cutoff,bool intact) {
    if(!std::isfinite(cutoff)||cutoff<0)return Error{ErrorCode::invalid_input,"Invalid evaluation cutoff"};
    const auto& trips=registry.trips();std::vector<std::optional<double>> completion(trips.size());std::vector<bool> infeasible(trips.size(),false);
    auto observed=journal.observedThrough(cutoff);if(auto* error=std::get_if<Error>(&observed))return *error;
    for(const auto& e:std::get<std::vector<RecordedEvent>>(observed))if(e.trip){
        if(*e.trip>=trips.size())return Error{ErrorCode::conflict,"Evidence references unknown cohort member"};
        if(e.kind==EventKind::destination_complete){if(completion[*e.trip])return Error{ErrorCode::conflict,"Duplicate original completion"};completion[*e.trip]=e.occurred_s;}
        if(e.kind==EventKind::infeasible_trip)infeasible[*e.trip]=true;
    }
    Evaluation result;result.originals=trips.size();
    for(std::size_t i=0;i<trips.size();++i){
        if(infeasible[i])++result.infeasible;
        if(completion[i]){
            // Subtract in extended precision from exact original milliseconds.
            const long double duration=static_cast<long double>(*completion[i])-static_cast<long double>(trips[i].original.time_ms)/1000.0L;
            if(duration<0)return Error{ErrorCode::numeric,"Completion precedes exact original call"};
            const double value=static_cast<double>(duration);
            if(!std::isfinite(value)||value>std::numeric_limits<double>::max()-result.partial_sum_s)return Error{ErrorCode::numeric,"Evaluation overflow"};
            result.partial_sum_s+=value;++result.completed;
        }
    }
    if(intact&&result.completed==result.originals&&!result.infeasible)result.total_s=result.partial_sum_s;
    return result;
}
} // namespace smartelevator
