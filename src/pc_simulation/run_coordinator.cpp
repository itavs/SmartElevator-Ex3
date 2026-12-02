#include "smartelevator/run_coordinator.hpp"
#include <cmath>
#include <new>

namespace smartelevator {
#define SIM_CHECK(operation) do {auto&& checked=(operation);if(auto* error=std::get_if<Error>(&checked))return *error;} while(false)
struct RunSession::State {
    SimulationConfig config;
    std::vector<Request> originals;
    RunSettings settings;
    ScenarioSource source;
    SimulationEngine engine;
    RunResult result;
    LocalAllocationAdapter endpoint;
    std::set<std::string> reserved_ids;
    std::vector<std::optional<std::string>> pending;
    using Opportunity=std::pair<std::string,std::uint64_t>;
    std::vector<std::set<Opportunity>> spent;
    std::uint64_t retry_serial=0, sequence=0;
    bool evidence_intact=true, stopped=false, paused=true, consumed=false;
    State(const SimulationConfig& c,const std::vector<Request>& r,const RunSettings& s,AllocationPolicy policy):
        config(c),originals(r),settings(s),source(s.max_attempts),result(s.max_events),
        endpoint(policy,{1024,s.max_stops,s.max_attempts,16*1024*1024,1000000}),pending(r.size()),spent(r.size()) {}
    Result<void> initialize(){
        SIM_CHECK(validateRunSettings(settings));
        if(!config.building.floors.range)std::sort(config.building.floors.values.begin(),config.building.floors.values.end());
        for(auto& e:config.building.elevators)if(!e.floors.range)std::sort(e.floors.values.begin(),e.floors.values.end());
        SIM_CHECK(source.load(originals,config));
        for(const auto& r:originals){auto view=allocationView(r);SIM_CHECK(view);if(std::get<OnlineRequest>(view).time_s>settings.max_time_s)return Error{ErrorCode::unsupported_domain,"Original time exceeds declared physical run range"};}
        SIM_CHECK(engine.initialize(config,settings));
        SIM_CHECK(result.registry.initialize(source.originalCohort(),config,settings));
        // Fixed platform support limits, never the private future scenario length.
        SIM_CHECK(endpoint.configure(config));auto ready=endpoint.isReady();SIM_CHECK(ready);
        if(!std::get<bool>(ready))return Error{ErrorCode::not_ready,"Local allocator initialization not established"};
        for(const auto& r:originals)reserved_ids.insert(r.request_id);
        SIM_CHECK(refresh());
        // Validate all possible service transforms before execution; retain original latent per trip.
        for(std::size_t i=0;i<originals.size();++i){
            bool feasible=false;
            for(const auto& e:config.building.elevators)if(e.floors.contains(originals[i].src)&&e.floors.contains(originals[i].dst)){
                auto service=serviceDuration(result.registry.trips()[i].latent,e.boarding_time_s);SIM_CHECK(service);
                if(std::get<double>(service)>settings.max_time_s)return Error{ErrorCode::unsupported_domain,"Service sample exceeds declared physical range"};
                if(std::get<double>(service)>0&&settings.max_time_s+std::get<double>(service)==settings.max_time_s)return Error{ErrorCode::unsupported_domain,"Positive service duration is below declared run-clock precision"};
                if(e.max_weight_kg>=settings.passenger_weight_kg)feasible=true;
            }
            if(!feasible)result.registry.markInfeasible(i);
        }
        return std::monostate{};
    }
    Result<void> record(EventKind kind,std::size_t trip,const std::string& attempt,const std::string& elevator=std::string{}){
        return result.journal.record({kind,engine.now(),engine.now(),0,trip,attempt,elevator,originals[trip].src});
    }
    Result<void> refresh(){
        const double before=engine.now();
        for(const auto& e:config.building.elevators){auto snapshot=engine.observe(e.id);SIM_CHECK(snapshot);SIM_CHECK(endpoint.observe(std::get<ElevatorState>(snapshot)));}
        if(engine.now()!=before)return Error{ErrorCode::conflict,"Observation advanced physical time"};
        return std::monostate{};
    }
    Result<void> allocate(const OnlineRequest& request,std::size_t trip){
        SIM_CHECK(record(EventKind::request_released,trip,request.request_id));SIM_CHECK(result.registry.release(request.request_id));
        if(result.registry.trips()[trip].infeasible){SIM_CHECK(record(EventKind::infeasible_trip,trip,request.request_id));return std::monostate{};}
        SIM_CHECK(refresh());
        SIM_CHECK(endpoint.submit(request));
        auto received=endpoint.poll();SIM_CHECK(received);auto response=std::get<std::optional<Response>>(std::move(received));
        if(!response||response->request_id!=request.request_id)return Error{ErrorCode::conflict,"Missing or mismatched local response"};
        auto spec=std::find_if(config.building.elevators.begin(),config.building.elevators.end(),[&](const ElevatorSpec& e){return e.id==response->elevator_id;});
        if(spec==config.building.elevators.end()||!spec->floors.contains(request.src)||!spec->floors.contains(request.dst))return Error{ErrorCode::conflict,"Response elevator is invalid"};
        result.pending_response=std::move(response);const auto& fixed=*result.pending_response;
        SIM_CHECK(record(EventKind::allocation_computed,trip,request.request_id));
        SIM_CHECK(record(EventKind::response_received,trip,request.request_id,fixed.elevator_id));SIM_CHECK(result.registry.assign(fixed));
        auto service=serviceDuration(result.registry.trips()[trip].latent,spec->boarding_time_s);SIM_CHECK(service);
        auto current=engine.plan(fixed.elevator_id);SIM_CHECK(current);
        auto proposal=ServiceScheduler::append(std::get<StopPlan>(current),trip,request,settings.passenger_weight_kg,std::get<double>(service));SIM_CHECK(proposal);
        SIM_CHECK(engine.accept(std::get<StopPlan>(proposal)));
        SIM_CHECK(record(EventKind::plan_accepted,trip,request.request_id,fixed.elevator_id));
        // Genuine fresh complete captures AFTER actual plan acceptance; one decision in flight.
        SIM_CHECK(refresh());result.pending_response.reset();return std::monostate{};
    }
    Result<void> action(){
        for(;;){
            // Drain causally ordered committed physical facts, including legitimate zero durations.
            if(engine.nextEventTime()&&*engine.nextEventTime()==engine.now()){
                auto physical=engine.step();SIM_CHECK(physical);const auto fact=std::get<RecordedEvent>(physical);
                SIM_CHECK(result.journal.record(fact));SIM_CHECK(result.registry.apply(fact));
                if(fact.kind==EventKind::pickup_failed){
                    const auto trip=*fact.trip;std::string id;
                    do {if(retry_serial==std::numeric_limits<std::uint64_t>::max())return Error{ErrorCode::resource_limit,"Retry identity counter exhausted"};id="Retry"+std::to_string(++retry_serial);}while(reserved_ids.count(id));
                    reserved_ids.insert(id);const auto& original=originals[trip];
                    SIM_CHECK(result.registry.addAttempt({id,engine.now(),original.src,original.dst},trip,settings.max_attempts));
                    SIM_CHECK(record(EventKind::request_created,trip,id));pending[trip]=std::move(id);
                }
                return std::monostate{};
            }
            // All due originals preserve exact canonical input order; retries cannot overtake them.
            if(source.releasedCount()<originals.size()){
                const auto trip=source.releasedCount();auto next=allocationView(originals[trip]);SIM_CHECK(next);
                if(std::get<OnlineRequest>(next).time_s==engine.now()){
                    auto release=source.releaseNext(originals[trip].time_ms);SIM_CHECK(release);auto request=std::get<std::optional<OnlineRequest>>(release);
                    if(!request)return Error{ErrorCode::conflict,"Source failed to expose due original"};
                    SIM_CHECK(result.registry.addAttempt(*request,trip,settings.max_attempts));SIM_CHECK(record(EventKind::request_created,trip,request->request_id));
                    SIM_CHECK(allocate(*request,trip));return std::monostate{};
                }
            }
            bool retried=false;
            for(std::size_t trip=0;trip<pending.size();++trip)if(pending[trip]){
                const auto& original=originals[trip];std::set<Opportunity> available;
                for(const auto& e:config.building.elevators)if(e.floors.contains(original.src)&&e.floors.contains(original.dst)&&engine.canBoard(e.id,settings.passenger_weight_kg))available.emplace(e.id,engine.capacityEpoch(e.id));
                bool new_opportunity=false;for(const auto& token:available)if(!spent[trip].count(token))new_opportunity=true;
                if(!new_opportunity)continue;
                // Consume every currently available opportunity token, so identical capacity cannot spin.
                spent[trip].insert(available.begin(),available.end());
                const auto id=*pending[trip];const auto request=result.registry.attempts().at(id).request;
                SIM_CHECK(allocate(request,trip));pending[trip].reset();retried=true;break;
            }
            if(retried)return std::monostate{};
            auto next=engine.nextEventTime();
            if(source.releasedCount()<originals.size()){
                const double creation=std::get<OnlineRequest>(allocationView(originals[source.releasedCount()])).time_s;
                if(!next||creation<*next)next=creation;
            }
            if(!next){
                const bool all_exited=std::all_of(result.registry.trips().begin(),result.registry.trips().end(),[](const PassengerTrip& p){return p.exit_s.has_value();});
                stopped=true;result.outcome=all_exited?RunOutcome::completed:RunOutcome::quiescent;
                result.reason=all_exited?"All original passengers completed physical exit":"Quiescent with unfinished/infeasible originals and no qualifying retry progress";
                return std::monostate{};
            }
            if(settings.cutoff_s&&*next>*settings.cutoff_s){SIM_CHECK(engine.advanceTo(*settings.cutoff_s));stopped=true;result.outcome=RunOutcome::cutoff;result.reason="Explicit run cutoff with pending obligations retained";return std::monostate{};}
            SIM_CHECK(engine.advanceTo(*next));
        }
    }
    Result<void> finish(){
        if(result.outcome!=RunOutcome::completed){auto terminal=result.journal.record({EventKind::run_incomplete,engine.now(),engine.now(),0,std::nullopt,"","",0});if(std::holds_alternative<Error>(terminal))evidence_intact=false;}
        result.finished_s=engine.now();
        auto evaluation=Evaluator::evaluate(result.registry,result.journal,engine.now(),evidence_intact);
        if(auto* error=std::get_if<Error>(&evaluation)){result.outcome=RunOutcome::failed;result.reason=error->message;result.evaluation.originals=originals.size();}
        else result.evaluation=std::get<Evaluation>(evaluation);
        for(const auto& e:config.building.elevators){auto state=engine.observe(e.id);SIM_CHECK(state);result.final_states.push_back(std::get<ElevatorState>(std::move(state)));}
        return std::monostate{};
    }
};
RunSession::RunSession(std::unique_ptr<State> state):state_(std::move(state)) {}
RunSession::~RunSession()=default;
Result<std::unique_ptr<RunSession>> RunSession::prepare(const SimulationConfig& c,const std::vector<Request>& r,const RunSettings& s,AllocationPolicy policy){
    try {auto state=std::make_unique<State>(c,r,s,policy);SIM_CHECK(state->initialize());return std::unique_ptr<RunSession>(new RunSession(std::move(state)));}
    catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Run preparation/report allocation failed; no complete result available"};}
}
void RunSession::pause(){if(!state_->stopped&&!state_->paused){state_->paused=true;++state_->sequence;}}
void RunSession::resume(){if(!state_->stopped&&state_->paused){state_->paused=false;++state_->sequence;}}
bool RunSession::terminal() const {return state_->stopped;}
bool RunSession::paused() const {return state_->paused;}
double RunSession::now() const {return state_->engine.now();}
std::uint64_t RunSession::sequence() const {return state_->sequence;}
std::optional<double> RunSession::nextActionTime() const {
    if(state_->stopped)return std::nullopt;
    const auto& s=*state_;auto next=s.engine.nextEventTime();
    if(s.source.releasedCount()<s.originals.size()){
        const auto& r=s.originals[s.source.releasedCount()];const double t=static_cast<double>(r.time_ms)/1000.0;
        if(!next||t<*next)next=t;
    }
    for(std::size_t trip=0;trip<s.pending.size();++trip)if(s.pending[trip])for(const auto& e:s.config.building.elevators){
        const auto& r=s.originals[trip];
        if(e.floors.contains(r.src)&&e.floors.contains(r.dst)&&s.engine.canBoard(e.id,s.settings.passenger_weight_kg)&&!s.spent[trip].count({e.id,s.engine.capacityEpoch(e.id)}))return s.engine.now();
    }
    if(!next)return s.engine.now();
    if(s.settings.cutoff_s&&*next>*s.settings.cutoff_s)return s.settings.cutoff_s;
    return next;
}
Result<void> RunSession::perform(){
    if(state_->stopped||state_->consumed)return Error{ErrorCode::not_ready,"Run is terminal"};
    try {
        auto status=state_->action();
        if(auto* error=std::get_if<Error>(&status)){state_->result.outcome=RunOutcome::failed;state_->result.reason=error->message;state_->evidence_intact=false;state_->stopped=true;}
    }catch(const std::bad_alloc&){state_->result.outcome=RunOutcome::failed;state_->result.reason="Physical run allocation failed; evidence may be incomplete";state_->evidence_intact=false;state_->stopped=true;}
    ++state_->sequence;
    if(state_->stopped){try {SIM_CHECK(state_->finish());}catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Run preparation/report allocation failed; no complete result available"};}}
    return std::monostate{};
}
Result<void> RunSession::advance(){if(state_->paused)return Error{ErrorCode::not_ready,"Session is paused"};return perform();}
Result<void> RunSession::singleStep(){if(!state_->paused)return Error{ErrorCode::not_ready,"Pause before single-step"};return perform();}
Result<void> RunSession::cancel(){
    if(state_->stopped)return Error{ErrorCode::not_ready,"Run is already terminal"};
    state_->stopped=true;state_->result.outcome=RunOutcome::cancelled;state_->result.reason="Run cancelled with pending obligations retained";++state_->sequence;
    try {return state_->finish();}catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Cancellation report allocation failed"};}
}
const RunResult* RunSession::finalResult() const {return state_->stopped&&!state_->consumed?&state_->result:nullptr;}
Result<RunResult> RunSession::takeResult(){if(!state_->stopped||state_->consumed)return Error{ErrorCode::not_ready,"Final result is unavailable"};state_->consumed=true;return std::move(state_->result);}
Result<GuiSnapshot> RunSession::snapshot() const {
    if(state_->consumed)return Error{ErrorCode::not_ready,"Result was already transferred"};
    try {
        const auto& s=*state_;const auto& floors=s.config.building.floors;
        GuiSnapshot view{};view.sequence=s.sequence;view.virtual_time_s=s.engine.now();view.next_boundary_s=nextActionTime();view.paused=s.paused;view.terminal=s.stopped;
        view.status=s.stopped?(s.result.outcome==RunOutcome::completed?"Completed":s.result.outcome==RunOutcome::cancelled?"Cancelled":s.result.outcome==RunOutcome::failed?"Failed":"Incomplete"):(s.paused?"Paused":"Running");
        view.reason=s.stopped?s.result.reason:"";view.building_name=s.config.building.name;view.min_floor=floors.at(0);view.max_floor=floors.at(floors.size()-1);
        const auto labels=std::min<std::uint64_t>(32,floors.size());for(std::uint64_t n=0;n<labels;++n)view.floor_labels.push_back(floors.at(labels==1?0:n*(floors.size()-1)/(labels-1)));
        for(const auto& e:s.config.building.elevators){auto display=s.engine.display(e.id);SIM_CHECK(display);view.elevators.push_back(std::get<ElevatorDisplay>(std::move(display)));}
        auto evaluation=Evaluator::evaluate(s.result.registry,s.result.journal,s.engine.now(),s.evidence_intact);SIM_CHECK(evaluation);view.evaluation=std::get<Evaluation>(evaluation);
        view.released_originals=s.source.releasedCount();view.attempts=s.result.registry.attempts().size();view.failed_attempts=0;view.pending_retries=0;view.actual_stops=0;
        for(const auto& pair:s.result.registry.attempts())view.failed_attempts+=pair.second.stage==AttemptStage::failed;
        for(const auto& retry:s.pending)view.pending_retries+=retry.has_value();
        const auto& records=s.result.journal.records();for(const auto& e:records)view.actual_stops+=e.kind==EventKind::actual_stop;
        const auto start=records.size()>64?records.size()-64:0;view.recent_events.assign(records.begin()+static_cast<std::ptrdiff_t>(start),records.end());
        return view;
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Presentation snapshot allocation failed"};}
}
Result<RunResult> RunCoordinator::run(const SimulationConfig& c,const std::vector<Request>& r,const RunSettings& s,AllocationPolicy policy){
    auto prepared=RunSession::prepare(c,r,s,policy);SIM_CHECK(prepared);auto session=std::move(std::get<std::unique_ptr<RunSession>>(prepared));session->resume();
    while(!session->terminal())SIM_CHECK(session->advance());
    return session->takeResult();
}
#undef SIM_CHECK
} // namespace smartelevator
