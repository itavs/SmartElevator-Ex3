#include "smartelevator/allocation_engine.hpp"
#include <cmath>
#include <limits>
#include <new>

namespace smartelevator {
namespace {
std::uint64_t distance(Floor a,Floor b) {
    return a>=b?std::uint64_t(a)-std::uint64_t(b):std::uint64_t(b)-std::uint64_t(a);
}
bool same(const OnlineRequest& a,const OnlineRequest& b) {
    return a.request_id==b.request_id&&a.time_s==b.time_s&&a.src==b.src&&a.dst==b.dst;
}
}
std::optional<std::size_t> AllocationEngine::index(const std::string& id) const {
    for(std::size_t i=0;i<cars_.size();++i)if(config_.building.elevators[i].id==id)return i;
    return std::nullopt;
}
Result<void> AllocationEngine::initialize(const SimulationConfig& config) {
    if(initialized_)return Error{ErrorCode::conflict,"Core is already configured for this run"};
    if(policy_!=AllocationPolicy::estimated_destination&&policy_!=AllocationPolicy::nearest_source)return Error{ErrorCode::invalid_input,"Unknown allocation policy"};
    try {
        if(config.building.elevators.size()>limits_.elevators)return Error{ErrorCode::resource_limit,"Fleet budget exceeded"};
        std::size_t bytes=0,floors=config.building.floors.values.size();
        auto admit=[&](const std::string& s){if(s.size()>limits_.text_bytes-bytes)return false;bytes+=s.size();return true;};
        if(floors>limits_.floor_entries||!admit(config.seed)||!admit(config.building.name))return Error{ErrorCode::resource_limit,"Static configuration budget exceeded"};
        if(config.building.address&&!admit(*config.building.address))return Error{ErrorCode::resource_limit,"Address budget exceeded"};
        if(config.building.metadata)for(const auto* s:{&config.building.metadata->building_type,&config.building.metadata->timezone,&config.building.metadata->notes})
            if(*s&&!admit(**s))return Error{ErrorCode::resource_limit,"Metadata budget exceeded"};
        for(const auto& e:config.building.elevators) {
            if(e.floors.values.size()>limits_.floor_entries-floors||!admit(e.id)||!admit(e.id))return Error{ErrorCode::resource_limit,"Elevator configuration budget exceeded"};
            floors+=e.floors.values.size();
        }
        auto owned=config;
        if(!owned.building.floors.range)std::sort(owned.building.floors.values.begin(),owned.building.floors.values.end());
        for(auto& e:owned.building.elevators)if(!e.floors.range)std::sort(e.floors.values.begin(),e.floors.values.end());
        auto validation=validateConfiguration(owned);if(auto* error=std::get_if<Error>(&validation))return *error;
        std::vector<Car> cars;cars.reserve(config.building.elevators.size());
        for(const auto& e:owned.building.elevators) {
            double service=0;
            if(policy_==AllocationPolicy::estimated_destination) {
                auto estimate=expectedService(e.boarding_time_s);if(auto* error=std::get_if<Error>(&estimate))return *error;
                service=std::get<double>(estimate);
            }
            cars.push_back({{e.id,0,e.initial_floor,{},std::nullopt,std::nullopt},false,false,service,nullptr});
        }
        config_=std::move(owned);cars_=std::move(cars);text_bytes_=bytes;initialized_=true;
        return std::monostate{};
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Configuration allocation failed"};}
}
Result<void> AllocationEngine::observe(const ElevatorState& s) {
    if(!initialized_)return Error{ErrorCode::not_ready,"Core is not initialized"};
    if(faulted_)return Error{ErrorCode::session_fault,"Session recovery is not implemented"};
    auto id=index(s.elevator_id);
    auto invalid=[&](std::string message)->Result<void>{faulted_=true;return Error{ErrorCode::session_fault,std::move(message)};};
    if(!id)return invalid("Unknown elevator observation");
    auto& car=cars_[*id];const auto& spec=config_.building.elevators[*id];
    if(!std::isfinite(s.time_s)||s.time_s<0||!config_.building.floors.contains(s.floor))return invalid("Invalid observation time/floor");
    if(car.observed&&s.time_s<car.state.time_s)return invalid("Observation capture time regressed; prior state retained");
    if((s.persons&&*s.persons>spec.max_persons)||(s.load_kg&&(!std::isfinite(*s.load_kg)||*s.load_kg<0||*s.load_kg>spec.max_weight_kg)))return invalid("Contradictory occupancy aggregate");
    for(auto f:s.queue)if(!spec.floors.contains(f))return invalid("Queue contains an unserved stop");
    const auto other=queue_entries_-car.state.queue.size();
    if(s.queue.size()>limits_.queue_entries-other){faulted_=true;return Error{ErrorCode::resource_limit,"Observation queue budget exceeded"};}
    try {
        auto owned=s; // Complete copy before replacing the last accepted observation.
        car.state=std::move(owned);car.observed=true;car.refreshed=true;car.shadow=nullptr;
        queue_entries_=other+s.queue.size();nominal_reference_=std::max(nominal_reference_,s.time_s);
        return std::monostate{};
    }catch(const std::bad_alloc&){faulted_=true;return Error{ErrorCode::resource_limit,"Observation storage failed; prior observation retained"};}
}
Result<double> AllocationEngine::score(std::size_t i,const OnlineRequest& r) const {
    const auto& car=cars_[i];const auto& spec=config_.building.elevators[i];
    double total=0;Floor tail=car.state.floor;
    auto add=[&](double cost){if(!std::isfinite(cost)||cost<0||cost>std::numeric_limits<double>::max()-total)return false;total+=cost;return true;};
    Floor origin=tail; double travel_s=0;
    auto leg=[&](Floor f)->Result<void>{
        auto d=distance(tail,f);
        if(d>9007199254740991ull)return Error{ErrorCode::unsupported_domain,"ETD distance exceeds exact binary64 integer domain"};
        auto travel=travelTime(static_cast<double>(d),spec.max_speed_floors_per_s,spec.acceleration_floors_per_s2);
        if(auto* e=std::get_if<Error>(&travel))return *e;
        if(!add(std::get<double>(travel)))return Error{ErrorCode::numeric,"ETD sum overflow"};
        if(trace_){origin=tail;travel_s=std::get<double>(travel);}
        tail=f;return std::monostate{};
    };
    // Every anonymous raw visit charges travel + doors, never fictional passengers.
    for(auto f:car.state.queue) {
        auto result=leg(f);if(auto* e=std::get_if<Error>(&result))return *e;
        if(!add(spec.door_open_s)||!add(spec.door_close_s))return Error{ErrorCode::numeric,"Raw stop cost overflow"};
        if(trace_)trace_->leg(spec.id,"queue",origin,f,travel_s,spec.door_open_s,0,spec.door_close_s,total);
    }
    if(car.shadow)for(auto f:{car.shadow->request.src,car.shadow->request.dst}) {
        auto result=leg(f);if(auto* e=std::get_if<Error>(&result))return *e;
        if(!add(spec.door_open_s)||!add(car.service)||!add(spec.door_close_s))return Error{ErrorCode::numeric,"Shadow service cost overflow"};
        if(trace_)trace_->leg(spec.id,"shadow",origin,f,travel_s,spec.door_open_s,car.service,spec.door_close_s,total);
    }
    auto source=leg(r.src);if(auto* e=std::get_if<Error>(&source))return *e;
    if(!add(spec.door_open_s)||!add(car.service)||!add(spec.door_close_s))return Error{ErrorCode::numeric,"Source service cost overflow"};
    if(trace_)trace_->leg(spec.id,"pickup",origin,r.src,travel_s,spec.door_open_s,car.service,spec.door_close_s,total);
    auto destination=leg(r.dst);if(auto* e=std::get_if<Error>(&destination))return *e;
    if(!add(spec.door_open_s))return Error{ErrorCode::numeric,"Destination service cost overflow"};
    if(trace_)trace_->leg(spec.id,"destination",origin,r.dst,travel_s,spec.door_open_s,0,0,total);
    return total==0?0.0:total;
}
Result<Response> AllocationEngine::allocate(const OnlineRequest& r) {
    if(!initialized_)return Error{ErrorCode::not_ready,"Core is not initialized"};
    try {
        auto validation=validateRequest(r,config_);if(auto* e=std::get_if<Error>(&validation))return *e;
        auto record=history_.find(r.request_id);
        if(record!=history_.end()) {
            if(!same(record->second.request,r))return Error{ErrorCode::conflict,"Request ID has conflicting parsed fields"};
            if(record->second.response) {
                if(trace_)trace_->decision(*record->second.response,true,"exact_replay");
                return *record->second.response;
            }
        }else {
            if(history_.size()>=limits_.history_entries||r.request_id.size()>(limits_.text_bytes-text_bytes_)/2)return Error{ErrorCode::resource_limit,"Request history admission failed"};
            record=history_.emplace(r.request_id,Record{r,std::nullopt}).first;
            text_bytes_+=2*r.request_id.size();
        }
        nominal_reference_=std::max(nominal_reference_,r.time_s);
        if(faulted_)return Error{ErrorCode::session_fault,"Session is faulted; no new choice"};
        for(const auto& car:cars_)if(!car.observed||!car.refreshed)return Error{ErrorCode::not_ready,"Initial or post-acceptance all-elevator refresh is missing"};
        std::optional<std::size_t> best;
        double best_time=0;std::uint64_t best_distance=0;bool best_risk=false;
        const char* reason="first_candidate";
        for(std::size_t i=0;i<cars_.size();++i) {
            const auto& spec=config_.building.elevators[i];const auto& car=cars_[i];
            if(trace_)trace_->observation(car.state,car.shadow?&car.shadow->request:nullptr);
            if(!spec.floors.contains(r.src)||!spec.floors.contains(r.dst)){
                if(trace_)trace_->excluded(spec.id,!spec.floors.contains(r.src)?"source_not_served":"destination_not_served");
                continue;
            }
            const bool full=(car.state.persons&&*car.state.persons>=spec.max_persons)||(car.state.load_kg&&*car.state.load_kg>=spec.max_weight_kg);
            const bool risk=full&&car.state.queue.empty()&&!car.shadow;
            if(policy_==AllocationPolicy::estimated_destination) {
                auto cost=score(i,r);if(auto* e=std::get_if<Error>(&cost))return *e;
                const auto time=std::get<double>(cost);
                const bool leads=!best||(risk!=best_risk?!risk:(time!=best_time?time<best_time:byteLess(spec.id,config_.building.elevators[*best].id)));
                if(trace_) {
                    const char* basis=!best?"first_candidate":risk!=best_risk?"preferred_capacity_pool":
                                      time!=best_time?"lower_etd":"id_tie";
                    trace_->candidate(spec.id,full,risk,time,leads,basis);
                    // The last comparison also explains why the incumbent survived.
                    reason=basis;
                }
                if(leads){best=i;best_time=time;best_risk=risk;}
            }else {
                const auto d=distance(car.state.floor,r.src);
                if(!best||d<best_distance||(d==best_distance&&byteLess(spec.id,config_.building.elevators[*best].id))){best=i;best_distance=d;}
            }
        }
        if(!best)return Error{ErrorCode::infeasible,"No elevator serves both endpoints"};
        const auto& chosen=config_.building.elevators[*best].id;
        const auto free=limits_.text_bytes-text_bytes_;
        if(r.request_id.size()>free||chosen.size()>free-r.request_id.size())return Error{ErrorCode::resource_limit,"Final-choice text admission failed"};
        Response returned{r.request_id,chosen},stored=returned;
        // Nonthrowing moves/pointer/flag updates after all throwing allocations.
        record->second.response.emplace(std::move(stored));cars_[*best].shadow=&record->second;
        text_bytes_+=r.request_id.size()+chosen.size();
        for(auto& car:cars_)car.refreshed=false;
        if(trace_)trace_->decision(returned,false,reason);
        return returned;
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Allocation storage failed; no new orphan choice/shadow"};}
}
Result<PredictionStatus> AllocationEngine::inspect(const std::string& id) const {
    auto i=index(id);if(!i)return Error{ErrorCode::invalid_input,"Unknown elevator"};
    const auto& c=cars_[*i];
    PredictionStatus status{c.observed,c.refreshed,c.shadow!=nullptr,!c.state.persons||!c.state.load_kg,c.state.queue.size(),c.state.time_s,nominal_reference_};
    status.anonymous_service_unknown=!c.state.queue.empty();
    return status;
}
} // namespace smartelevator
