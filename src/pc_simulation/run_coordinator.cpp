#include "smartelevator/run_coordinator.hpp"
#include <cmath>
#include <new>

namespace smartelevator {
// Local propagation only; no exception control flow for expected failures.
#define SIM_CHECK(operation) do {auto checked=(operation);if(auto* error=std::get_if<Error>(&checked))return *error;} while(false)
Result<RunResult> RunCoordinator::run(const SimulationConfig& input,const std::vector<Request>& originals,const RunSettings& settings,AllocationPolicy policy) {
    try {
        SIM_CHECK(validateRunSettings(settings));
        auto config=input;
        if(!config.building.floors.range)std::sort(config.building.floors.values.begin(),config.building.floors.values.end());
        for(auto& e:config.building.elevators)if(!e.floors.range)std::sort(e.floors.values.begin(),e.floors.values.end());
        ScenarioSource source(settings.max_attempts);SIM_CHECK(source.load(originals,config));
        for(const auto& r:originals){auto view=allocationView(r);SIM_CHECK(view);if(std::get<OnlineRequest>(view).time_s>settings.max_time_s)return Error{ErrorCode::unsupported_domain,"Original time exceeds declared physical run range"};}
        SimulationEngine engine;SIM_CHECK(engine.initialize(config,settings));
        RunResult result(settings.max_events);SIM_CHECK(result.registry.initialize(source.originalCohort(),config,settings));
        // Fixed platform support limits, never the private future scenario length.
        LocalAllocationAdapter endpoint(policy,{1024,settings.max_stops,settings.max_attempts,16*1024*1024,1000000});
        SIM_CHECK(endpoint.configure(config));auto ready=endpoint.isReady();SIM_CHECK(ready);
        if(!std::get<bool>(ready))return Error{ErrorCode::not_ready,"Local allocator initialization not established"};
        std::set<std::string> reserved_ids;for(const auto& r:originals)reserved_ids.insert(r.request_id);
        std::vector<std::optional<std::string>> pending(originals.size());
        using Opportunity=std::pair<std::string,std::uint64_t>;
        std::vector<std::set<Opportunity>> spent(originals.size());
        std::uint64_t retry_serial=0;
        bool evidence_intact=true;
        auto record=[&](EventKind kind,std::size_t trip,const std::string& attempt,const std::string& elevator=std::string{})->Result<void>{
            return result.journal.record({kind,engine.now(),engine.now(),0,trip,attempt,elevator,originals[trip].src});
        };
        auto refresh=[&]()->Result<void>{
            const double before=engine.now();
            for(const auto& e:config.building.elevators){auto snapshot=engine.observe(e.id);SIM_CHECK(snapshot);SIM_CHECK(endpoint.observe(std::get<ElevatorState>(snapshot)));}
            if(engine.now()!=before)return Error{ErrorCode::conflict,"Observation advanced physical time"};
            return std::monostate{};
        };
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
        auto allocate=[&](const OnlineRequest& request,std::size_t trip)->Result<void>{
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
        };
        auto execute=[&]()->Result<void>{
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
                    continue;
                }
                // All due originals preserve exact canonical input order; retries cannot overtake them.
                if(source.releasedCount()<originals.size()){
                    const auto trip=source.releasedCount();auto next=allocationView(originals[trip]);SIM_CHECK(next);
                    if(std::get<OnlineRequest>(next).time_s==engine.now()){
                        auto release=source.releaseNext(originals[trip].time_ms);SIM_CHECK(release);auto request=std::get<std::optional<OnlineRequest>>(release);
                        if(!request)return Error{ErrorCode::conflict,"Source failed to expose due original"};
                        SIM_CHECK(result.registry.addAttempt(*request,trip,settings.max_attempts));SIM_CHECK(record(EventKind::request_created,trip,request->request_id));
                        SIM_CHECK(allocate(*request,trip));continue;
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
                if(retried)continue;
                auto next=engine.nextEventTime();
                if(source.releasedCount()<originals.size()){
                    const double creation=std::get<OnlineRequest>(allocationView(originals[source.releasedCount()])).time_s;
                    if(!next||creation<*next)next=creation;
                }
                if(!next){
                    const bool all_exited=std::all_of(result.registry.trips().begin(),result.registry.trips().end(),[](const PassengerTrip& p){return p.exit_s.has_value();});
                    result.outcome=all_exited?RunOutcome::completed:RunOutcome::quiescent;
                    result.reason=all_exited?"All original passengers completed physical exit":"Quiescent with unfinished/infeasible originals and no qualifying retry progress";
                    return std::monostate{};
                }
                if(settings.cutoff_s&&*next>*settings.cutoff_s){SIM_CHECK(engine.advanceTo(*settings.cutoff_s));result.outcome=RunOutcome::cutoff;result.reason="Explicit run cutoff with pending obligations retained";return std::monostate{};}
                SIM_CHECK(engine.advanceTo(*next));
            }
        };
        Result<void> execution=std::monostate{};
        try {execution=execute();}catch(const std::bad_alloc&){execution=Error{ErrorCode::resource_limit,"Physical run allocation failed; evidence may be incomplete"};evidence_intact=false;}
        if(auto* error=std::get_if<Error>(&execution)){result.outcome=RunOutcome::failed;result.reason=error->message;evidence_intact=false;}
        if(result.outcome!=RunOutcome::completed){auto terminal=result.journal.record({EventKind::run_incomplete,engine.now(),engine.now(),0,std::nullopt,"","",0});if(std::holds_alternative<Error>(terminal))evidence_intact=false;}
        result.finished_s=engine.now();
        auto evaluation=Evaluator::evaluate(result.registry,result.journal,engine.now(),evidence_intact);
        if(auto* error=std::get_if<Error>(&evaluation)){result.outcome=RunOutcome::failed;result.reason=error->message;result.evaluation.originals=originals.size();}
        else result.evaluation=std::get<Evaluation>(evaluation);
        for(const auto& e:config.building.elevators){auto state=engine.observe(e.id);SIM_CHECK(state);result.final_states.push_back(std::get<ElevatorState>(std::move(state)));}
        return result;
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Run preparation/report allocation failed; no complete result available"};}
}
#undef SIM_CHECK
} // namespace smartelevator
