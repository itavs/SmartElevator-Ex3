#include "smartelevator/simulation_engine.hpp"
#include <cmath>
#include <new>

namespace smartelevator {
namespace {
bool sameVisit(const ServiceVisit& a,const ServiceVisit& b){return a.trip==b.trip&&a.request.request_id==b.request.request_id&&a.request.time_s==b.request.time_s&&a.request.src==b.request.src&&a.request.dst==b.request.dst&&a.pickup==b.pickup&&a.weight_kg==b.weight_kg&&a.service_s==b.service_s;}
Floor target(const ServiceVisit& v){return v.pickup?v.request.src:v.request.dst;}
}
std::optional<std::size_t> SimulationEngine::index(const std::string& id) const {
    for(std::size_t i=0;i<cars_.size();++i)if(config_.building.elevators[i].id==id)return i;
    return std::nullopt;
}
Result<void> SimulationEngine::initialize(const SimulationConfig& c,const RunSettings& settings) {
    if(initialized_)return Error{ErrorCode::conflict,"Physical engine is already initialized"};
    auto valid=validateRunSettings(settings);if(auto* e=std::get_if<Error>(&valid))return *e;
    auto owned=c;
    if(!owned.building.floors.range)std::sort(owned.building.floors.values.begin(),owned.building.floors.values.end());
    for(auto& e:owned.building.elevators)if(!e.floors.range)std::sort(e.floors.values.begin(),e.floors.values.end());
    valid=validateConfiguration(owned);if(auto* e=std::get_if<Error>(&valid))return *e;
    auto supported=[](const Floors& f){return f.range?f.min>=-1000000&&f.max<=1000000:std::all_of(f.values.begin(),f.values.end(),[](Floor v){return v>=-1000000&&v<=1000000;});};
    if(!supported(owned.building.floors))return Error{ErrorCode::unsupported_domain,"Physical floor coordinates exceed +/- one million"};
    std::vector<Car> cars;
    for(const auto& e:owned.building.elevators){
        if(e.max_speed_floors_per_s<1e-6||e.max_speed_floors_per_s>1e6||e.acceleration_floors_per_s2<1e-6||e.acceleration_floors_per_s2>1e6||e.door_open_s>settings.max_time_s||e.door_close_s>settings.max_time_s)
            return Error{ErrorCode::unsupported_domain,"Physical motion/door parameter exceeds supported numeric range"};
        for(double door:{e.door_open_s,e.door_close_s})if(door>0&&settings.max_time_s+door==settings.max_time_s)
            return Error{ErrorCode::unsupported_domain,"Positive door duration is below declared run-clock precision"};
        const double longest=static_cast<double>(e.floors.range?e.floors.max:e.floors.values.back())-static_cast<double>(e.floors.range?e.floors.min:e.floors.values.front());
        auto duration=travelTime(longest,e.max_speed_floors_per_s,e.acceleration_floors_per_s2);
        if(std::holds_alternative<Error>(duration)||std::get<double>(duration)>settings.max_time_s)return Error{ErrorCode::unsupported_domain,"Configured leg exceeds supported physical time range"};
        Car car;car.rest_floor=e.initial_floor;car.leg_from=e.initial_floor;cars.push_back(std::move(car));
    }
    config_=std::move(owned);cars_=std::move(cars);settings_=settings;initialized_=true;return std::monostate{};
}
Result<StopPlan> SimulationEngine::plan(const std::string& id) const {
    auto i=index(id);if(!i)return Error{ErrorCode::invalid_input,"Unknown physical elevator"};
    return StopPlan{id,cars_[*i].revision,cars_[*i].work};
}
Result<void> SimulationEngine::accept(const StopPlan& proposal) {
    auto id=index(proposal.elevator_id);if(!id)return Error{ErrorCode::invalid_input,"Unknown plan elevator"};
    auto& car=cars_[*id];const auto& spec=config_.building.elevators[*id];
    if(proposal.revision!=car.revision||proposal.work.size()<car.work.size()||!std::equal(car.work.begin(),car.work.end(),proposal.work.begin(),sameVisit))
        return Error{ErrorCode::conflict,"Plan changed existing work or used a stale revision"};
    std::size_t total=proposal.work.size();
    if(total>settings_.max_stops)return Error{ErrorCode::resource_limit,"Stop budget exceeded"};
    for(std::size_t i=0;i<cars_.size();++i)if(i!=*id){if(cars_[i].work.size()>settings_.max_stops-total)return Error{ErrorCode::resource_limit,"Stop budget exceeded"};total+=cars_[i].work.size();}
    std::map<std::string,ServiceVisit> pickup;
    std::set<std::string> destination;
    for(std::size_t i=car.work.size();i<proposal.work.size();++i){
        const auto& v=proposal.work[i];auto valid=validateRequest(v.request,config_);if(auto* e=std::get_if<Error>(&valid))return *e;
        if(v.request.time_s>now_||!spec.floors.contains(v.request.src)||!spec.floors.contains(v.request.dst)||!std::isfinite(v.weight_kg)||v.weight_kg<=0||!std::isfinite(v.service_s)||v.service_s<0||v.service_s>settings_.max_time_s)
            return Error{ErrorCode::invalid_input,"Invalid private service visit"};
        if(accepted_attempts_.count(v.request.request_id))return Error{ErrorCode::conflict,"Attempt was already planned"};
        if(v.pickup){if(!pickup.emplace(v.request.request_id,v).second)return Error{ErrorCode::conflict,"Repeated pickup work"};}
        else {
            auto source=pickup.find(v.request.request_id);
            if(source==pickup.end()||!destination.insert(v.request.request_id).second)return Error{ErrorCode::conflict,"Destination lacks unique preceding pickup"};
            auto expected=source->second;expected.pickup=false;if(!sameVisit(v,expected))return Error{ErrorCode::conflict,"Attempt service parameters changed"};
        }
    }
    if(pickup.size()!=destination.size())return Error{ErrorCode::conflict,"Plan contains unfinished source/destination pair"};
    if(pickup.size()>settings_.max_attempts-accepted_attempts_.size())return Error{ErrorCode::resource_limit,"Accepted attempt budget exceeded"};
    // All throwing copies precede the physical mutation, including ID admission.
    auto work=proposal.work;auto attempts=accepted_attempts_;
    for(const auto& pair:pickup)attempts.insert(pair.first);
    car.work=std::move(work);accepted_attempts_=std::move(attempts);++car.revision;
    if(car.phase==PhysicalPhase::idle&&!car.work.empty()){car.phase=PhysicalPhase::ready;car.due=now_;}
    return std::monostate{};
}
std::optional<double> SimulationEngine::nextEventTime() const {
    std::optional<double> time;
    for(const auto& c:cars_)if(c.phase!=PhysicalPhase::idle&&(!time||c.due<*time))time=c.due;
    return time;
}
Result<void> SimulationEngine::advanceTo(double t) {
    if(!initialized_)return Error{ErrorCode::not_ready,"Physical clock is not initialized"};
    const auto next=nextEventTime();
    if(!std::isfinite(t)||t<now_||t>settings_.max_time_s||(next&&t>*next))return Error{ErrorCode::invalid_input,"Clock cannot regress or skip a physical fact"};
    now_=t;return std::monostate{};
}
double SimulationEngine::position(std::size_t i) const {
    const auto& c=cars_[i];if(c.phase!=PhysicalPhase::moving)return static_cast<double>(c.rest_floor);
    const double elapsed=std::max(0.0,std::min(c.leg_duration,now_-c.leg_start));
    const double a=config_.building.elevators[i].acceleration_floors_per_s2;
    const double distance=std::abs(static_cast<double>(target(c.work.front()))-static_cast<double>(c.leg_from));
    double travelled;
    if(elapsed<=c.accel_time)travelled=0.5*a*elapsed*elapsed;
    else if(elapsed<=c.accel_time+c.cruise_time)travelled=0.5*a*c.accel_time*c.accel_time+c.peak_speed*(elapsed-c.accel_time);
    else {const double left=c.leg_duration-elapsed;travelled=distance-0.5*a*left*left;}
    travelled=std::max(0.0,std::min(distance,travelled));
    return static_cast<double>(c.leg_from)+(target(c.work.front())>=c.leg_from?travelled:-travelled);
}
Result<PhysicalView> SimulationEngine::physical(const std::string& id) const {
    auto i=index(id);if(!i)return Error{ErrorCode::invalid_input,"Unknown physical elevator"};const auto& c=cars_[*i];
    return PhysicalView{position(*i),c.phase,c.onboard.size(),c.load,c.phase==PhysicalPhase::entering};
}
Result<ElevatorState> SimulationEngine::observe(const std::string& id) const {
    auto i=index(id);if(!i)return Error{ErrorCode::invalid_input,"Unknown physical elevator"};const auto& c=cars_[*i];
    Floor floor=c.rest_floor;
    if(c.phase==PhysicalPhase::moving){
        const double p=position(*i);const bool up=target(c.work.front())>=c.leg_from;const auto& f=config_.building.floors;
        if(f.range)floor=static_cast<Floor>(up?std::floor(p):std::ceil(p));
        else if(up){auto j=std::upper_bound(f.values.begin(),f.values.end(),p);floor=*(j-1);}
        else {auto j=std::lower_bound(f.values.begin(),f.values.end(),p);floor=*j;}
    }
    ElevatorState result{id,now_,floor,{},static_cast<std::uint64_t>(c.onboard.size()),c.load};
    for(const auto& v:c.work)result.queue.push_back(target(v));
    return result;
}
bool SimulationEngine::canBoard(const std::string& id,double weight) const {
    auto i=index(id);if(!i||!std::isfinite(weight)||weight<=0)return false;const auto& c=cars_[*i];const auto& e=config_.building.elevators[*i];
    const bool reserved=c.phase==PhysicalPhase::entering;
    const double used=c.load+(reserved?c.work.front().weight_kg:0);
    return c.onboard.size()+std::size_t(reserved)<e.max_persons&&used<=e.max_weight_kg&&weight<=e.max_weight_kg-used;
}
std::uint64_t SimulationEngine::capacityEpoch(const std::string& id) const {auto i=index(id);return i?cars_[*i].capacity_epoch:0;}
Result<RecordedEvent> SimulationEngine::step() {
    auto next=nextEventTime();if(!next)return Error{ErrorCode::not_ready,"Physical engine is quiescent"};
    if(physical_id_>=settings_.max_events)return Error{ErrorCode::resource_limit,"Physical transition guard exhausted"};
    auto advanced=advanceTo(*next);if(auto* e=std::get_if<Error>(&advanced))return *e;
    std::optional<std::size_t> chosen;
    // Completed exits win independent equal-time facts; then exact elevator ID.
    for(std::size_t i=0;i<cars_.size();++i)if(cars_[i].phase!=PhysicalPhase::idle&&cars_[i].due==now_){
        bool better=!chosen;
        if(chosen){const bool exits=cars_[i].phase==PhysicalPhase::exiting,prior_exits=cars_[*chosen].phase==PhysicalPhase::exiting;
            better=exits!=prior_exits?exits:byteLess(config_.building.elevators[i].id,config_.building.elevators[*chosen].id);}
        if(better)chosen=i;
    }
    auto& c=cars_[*chosen];const auto& e=config_.building.elevators[*chosen];const auto v=c.work.front();
    RecordedEvent fact{EventKind::actual_stop,now_,now_,physical_id_+1,v.trip,v.request.request_id,e.id,target(v)};
    auto schedule=[&](double duration,PhysicalPhase phase)->Result<void>{auto t=addTime(now_,duration,settings_.max_time_s);if(auto* error=std::get_if<Error>(&t))return *error;c.due=std::get<double>(t);c.phase=phase;return std::monostate{};};
    Result<void> result=std::monostate{};
    switch(c.phase){
    case PhysicalPhase::ready:{
        const double d=std::abs(static_cast<double>(target(v))-c.rest_floor);
        if(d==0){result=schedule(e.door_open_s,PhysicalPhase::opening);break;}
        auto duration=travelTime(d,e.max_speed_floors_per_s,e.acceleration_floors_per_s2);if(auto* error=std::get_if<Error>(&duration))return *error;
        result=schedule(std::get<double>(duration),PhysicalPhase::moving);if(std::holds_alternative<Error>(result))break;
        c.leg_from=c.rest_floor;c.leg_start=now_;c.leg_duration=std::get<double>(duration);
        c.peak_speed=std::min(e.max_speed_floors_per_s,std::sqrt(d*e.acceleration_floors_per_s2));c.accel_time=c.peak_speed/e.acceleration_floors_per_s2;c.cruise_time=std::max(0.0,c.leg_duration-2*c.accel_time);
        fact.kind=EventKind::motion_started;fact.floor=c.rest_floor;break;
    }
    case PhysicalPhase::moving:result=schedule(e.door_open_s,PhysicalPhase::opening);if(!std::holds_alternative<Error>(result))c.rest_floor=target(v);break;
    case PhysicalPhase::opening:result=schedule(0,PhysicalPhase::service_begin);fact.kind=EventKind::doors_open;break;
    case PhysicalPhase::service_begin:
        if(v.pickup){
            if(canBoard(e.id,v.weight_kg)){
                result=schedule(v.service_s,PhysicalPhase::entering);fact.kind=EventKind::pickup;
            }else{
                result=schedule(e.door_close_s,PhysicalPhase::closing);if(std::holds_alternative<Error>(result))break;
                c.work.erase(std::remove_if(c.work.begin()+1,c.work.end(),[&](const ServiceVisit& s){return s.request.request_id==v.request.request_id;}),c.work.end());++c.revision;fact.kind=EventKind::pickup_failed;
            }
        }else{
            if(!c.onboard.count(v.request.request_id))return Error{ErrorCode::conflict,"Destination has no physical onboard passenger"};
            result=schedule(v.service_s,PhysicalPhase::exiting);fact.kind=EventKind::destination_complete;
        }
        break;
    case PhysicalPhase::entering:
        result=schedule(e.door_close_s,PhysicalPhase::closing);if(std::holds_alternative<Error>(result))break;
        c.onboard.emplace(v.request.request_id,v);c.load+=v.weight_kg;fact.kind=EventKind::boarding_complete;break;
    case PhysicalPhase::exiting:
        result=schedule(e.door_close_s,PhysicalPhase::closing);if(std::holds_alternative<Error>(result))break;
        c.onboard.erase(v.request.request_id);c.load=0;for(const auto& pair:c.onboard)c.load+=pair.second.weight_kg;++c.capacity_epoch;fact.kind=EventKind::physical_exit;break;
    case PhysicalPhase::closing:
        c.work.erase(c.work.begin());++c.revision;c.phase=c.work.empty()?PhysicalPhase::idle:PhysicalPhase::ready;c.due=now_;fact.kind=EventKind::doors_closed;break;
    case PhysicalPhase::idle:return Error{ErrorCode::conflict,"Idle car selected as physical event"};
    }
    if(auto* error=std::get_if<Error>(&result))return *error;
    ++physical_id_;return fact;
}
Result<StopPlan> ServiceScheduler::append(const StopPlan& current,std::size_t trip,const OnlineRequest& request,double weight,double service) {
    auto proposal=current;
    for(const auto& visit:proposal.work)if(visit.request.request_id==request.request_id)return Error{ErrorCode::conflict,"Scheduler cannot append the same attempt twice"};
    proposal.work.push_back({trip,request,true,weight,service});proposal.work.push_back({trip,request,false,weight,service});return proposal;
}
} // namespace smartelevator
