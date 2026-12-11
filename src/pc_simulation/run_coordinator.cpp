#include "smartelevator/run_coordinator.hpp"
#include <cmath>
#include <new>
#include "smartelevator/config.hpp"
#include <deque>

namespace smartelevator {
#define SIM_CHECK(operation) do {auto&& checked=(operation);if(auto* error=std::get_if<Error>(&checked))return *error;} while(false)
struct RunSession::State {
    SimulationConfig config;
    std::vector<Request> originals;
    RunSettings settings;
    ScenarioSource source;
    SimulationEngine engine;
    RunResult result;
    std::unique_ptr<AllocationEndpoint> endpoint;
    std::set<std::string> reserved_ids;
    std::vector<std::optional<std::string>> pending;
    using Opportunity=std::pair<std::string,std::uint64_t>;
    std::vector<std::set<Opportunity>> spent;
    std::uint64_t retry_serial=0, sequence=0;
    bool evidence_intact=true, stopped=false, paused=true, consumed=false;
    enum class RemoteStage {configuration,initial_observations,idle,pre_observations,request,post_observations,closing,idle_observations,paused_observations};
    RemoteStage remote_stage=RemoteStage::configuration;
    std::string raw_config;
    std::deque<std::pair<OnlineRequest,std::size_t>> waiting;
    std::optional<std::pair<OnlineRequest,std::size_t>> in_flight;
    std::optional<EndpointEvent> completion;
    double setup_started=0,mono_anchor=0,virtual_anchor=0,last_mono=0,last_contact=0,maintenance_started=0;
    bool resume_requested=false;
    bool clock_started=false,pause_requested=false,remote_step=false;
    State(const SimulationConfig& c,const std::vector<Request>& r,const RunSettings& s,AllocationPolicy policy,std::unique_ptr<AllocationEndpoint> ep={},std::string raw={}):
        config(c),originals(r),settings(s),source(s.max_attempts),result(s.max_events),
        endpoint(ep?std::move(ep):std::make_unique<LocalEndpoint>(policy,CoreLimits{1024,s.max_stops,s.max_attempts,16*1024*1024,1000000})),pending(r.size()),spent(r.size()),raw_config(std::move(raw)) {result.remote=endpoint->remote();}
    Result<void> initialize(){
        SIM_CHECK(validateRunSettings(settings));
        if(!config.building.floors.range)std::sort(config.building.floors.values.begin(),config.building.floors.values.end());
        for(auto& e:config.building.elevators)if(!e.floors.range)std::sort(e.floors.values.begin(),e.floors.values.end());
        SIM_CHECK(source.load(originals,config));
        for(const auto& r:originals){auto view=allocationView(r);SIM_CHECK(view);if(std::get<OnlineRequest>(view).time_s>settings.max_time_s)return Error{ErrorCode::unsupported_domain,"Original time exceeds declared physical run range"};}
        SIM_CHECK(engine.initialize(config,settings));
        SIM_CHECK(result.registry.initialize(source.originalCohort(),config,settings));
        // Fixed platform support limits, never the private future scenario length.
        if(result.remote){auto sampled=endpoint->sample();SIM_CHECK(sampled);setup_started=last_mono=std::get<EndpointSample>(sampled).monotonic_s;if(!std::isfinite(setup_started)||setup_started<0)return Error{ErrorCode::numeric,"Invalid initial remote monotonic clock"};}
        SIM_CHECK(endpoint->configure(config,std::move(raw_config)));
        if(!result.remote&&!endpoint->ready())return Error{ErrorCode::not_ready,"Local allocator initialization not established"};
        for(const auto& r:originals)reserved_ids.insert(r.request_id);
        if(!result.remote)SIM_CHECK(refresh());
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
        std::vector<ElevatorState> states;
        for(const auto& e:config.building.elevators){auto snapshot=engine.observe(e.id);SIM_CHECK(snapshot);states.push_back(std::get<ElevatorState>(std::move(snapshot)));}
        if(engine.now()!=before)return Error{ErrorCode::conflict,"Observation advanced physical time"};
        return endpoint->observations(std::move(states));
    }
    Result<void> allocate(const OnlineRequest& request,std::size_t trip){
        SIM_CHECK(record(EventKind::request_released,trip,request.request_id));SIM_CHECK(result.registry.release(request.request_id));
        if(result.registry.trips()[trip].infeasible){SIM_CHECK(record(EventKind::infeasible_trip,trip,request.request_id));return std::monostate{};}
        SIM_CHECK(refresh());
        SIM_CHECK(endpoint->submit(request));
        auto received=endpoint->sample();SIM_CHECK(received);auto event=std::get<EndpointSample>(std::move(received)).completion;
        auto response=event?std::move(event->response):std::nullopt;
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
    Result<void> physicalFact() {
        auto physical = engine.step();
        SIM_CHECK(physical);
        const auto fact = std::get<RecordedEvent>(physical);
        SIM_CHECK(result.journal.record(fact));
        SIM_CHECK(result.registry.apply(fact));
        if (fact.kind == EventKind::pickup_failed) {
            const auto trip = *fact.trip;
            std::string id;
            do {
                if (retry_serial == std::numeric_limits<std::uint64_t>::max())
                    return Error{ErrorCode::resource_limit, "Retry identity counter exhausted"};
                id = "Retry" + std::to_string(++retry_serial);
            } while (reserved_ids.count(id));
            reserved_ids.insert(id);
            const auto &original = originals[trip];
            SIM_CHECK(result.registry.addAttempt({id, engine.now(), original.src, original.dst}, trip,
                                                 settings.max_attempts));
            SIM_CHECK(record(EventKind::request_created, trip, id));
            pending[trip] = std::move(id);
        }
        return std::monostate{};
    }
    void anchorRemote(double mono) {
        virtual_anchor = engine.now();
        mono_anchor = mono;
        clock_started = true;
    }
    void safePause() {
        if (pause_requested) {
            paused = true;
            pause_requested = false;
            remote_step = false;
        }
    }
    Result<void> releaseRemote(OnlineRequest request, std::size_t trip) {
        SIM_CHECK(record(EventKind::request_released, trip, request.request_id));
        SIM_CHECK(result.registry.release(request.request_id));
        if (result.registry.trips()[trip].infeasible)
            return record(EventKind::infeasible_trip, trip, request.request_id);
        if (waiting.size() >= std::min<std::size_t>(64, settings.max_attempts))
            return Error{ErrorCode::resource_limit, "Released remote request queue exhausted"};
        waiting.emplace_back(std::move(request), trip);
        return std::monostate{};
    }
    Result<bool> retryRemote() {
        for (std::size_t trip = 0; trip < pending.size(); ++trip)
            if (pending[trip]) {
                std::set<Opportunity> available;
                const auto &original = originals[trip];
                for (const auto &car : config.building.elevators)
                    if (car.floors.contains(original.src) && car.floors.contains(original.dst) &&
                        engine.canBoard(car.id, settings.passenger_weight_kg))
                        available.emplace(car.id, engine.capacityEpoch(car.id));
                bool fresh = false;
                for (const auto &token : available)
                    if (!spent[trip].count(token))
                        fresh = true;
                if (!fresh)
                    continue;
                spent[trip].insert(available.begin(), available.end());
                const auto request = result.registry.attempts().at(*pending[trip]).request;
                SIM_CHECK(releaseRemote(request, trip));
                pending[trip].reset();
                return true;
            }
        return false;
    }
    Result<void> applyRemoteResponse() {
        if (!in_flight || !result.pending_response)
            return Error{ErrorCode::conflict, "No pending remote assignment"};
        const auto &request = in_flight->first;
        const auto trip = in_flight->second;
        const auto &response = *result.pending_response;
        if (response.request_id != request.request_id)
            return Error{ErrorCode::conflict, "Remote Response attempt mismatch"};
        auto spec = std::find_if(config.building.elevators.begin(), config.building.elevators.end(),
                                 [&](const ElevatorSpec &car) { return car.id == response.elevator_id; });
        if (spec == config.building.elevators.end() || !spec->floors.contains(request.src) ||
            !spec->floors.contains(request.dst))
            return Error{ErrorCode::conflict, "Remote Response elevator is ineligible"};
        // No fabricated allocation_computed event: this records PC receipt/provenance.
        SIM_CHECK(
            record(EventKind::remote_response_received, trip, request.request_id, response.elevator_id));
        SIM_CHECK(result.registry.assign(response));
        auto service = serviceDuration(result.registry.trips()[trip].latent, spec->boarding_time_s);
        SIM_CHECK(service);
        auto current = engine.plan(response.elevator_id);
        SIM_CHECK(current);
        auto proposal = ServiceScheduler::append(std::get<StopPlan>(current), trip, request,
                                                 settings.passenger_weight_kg, std::get<double>(service));
        SIM_CHECK(proposal);
        SIM_CHECK(engine.accept(std::get<StopPlan>(proposal)));
        SIM_CHECK(record(EventKind::plan_accepted, trip, request.request_id, response.elevator_id));
        // Capture every authoritative, complete queue immediately AFTER actual acceptance.
        return refresh();
    }
    Result<void> actionPausedRemote() {
        auto sampled = endpoint->sample();
        SIM_CHECK(sampled);
        auto sample = std::get<EndpointSample>(std::move(sampled));
        if (!std::isfinite(sample.monotonic_s) || sample.monotonic_s < last_mono)
            return Error{ErrorCode::numeric, "Paused endpoint clock regressed"};
        last_mono = sample.monotonic_s;
        if (remote_stage == RemoteStage::paused_observations) {
            if (!sample.completion)
                return std::monostate{};
            const auto &event = *sample.completion;
            if (event.kind != EndpointKind::observations || !std::isfinite(event.received_mono) ||
                event.received_mono > sample.monotonic_s || event.received_mono < maintenance_started)
                return event.error.value_or(
                    Error{ErrorCode::conflict, "Paused maintenance acknowledgment invalid"});
            result.paused_maintenance_s += event.received_mono - maintenance_started;
            last_contact = event.received_mono;
            remote_stage = RemoteStage::idle;
            if (resume_requested) {
                resume_requested = false;
                paused = false;
                anchorRemote(sample.monotonic_s);
            }
        } else if (remote_stage == RemoteStage::idle && sample.monotonic_s - last_contact >= 2) {
            maintenance_started = sample.monotonic_s;
            SIM_CHECK(refresh());
            remote_stage = RemoteStage::paused_observations;
        }
        return std::monostate{};
    }
    Result<void> actionRemote() {
        auto sampled = endpoint->sample();
        SIM_CHECK(sampled);
        auto sample = std::get<EndpointSample>(std::move(sampled));
        if (!std::isfinite(sample.monotonic_s) || sample.monotonic_s < last_mono)
            return Error{ErrorCode::numeric, "Remote monotonic clock regressed"};
        last_mono = sample.monotonic_s;
        if (sample.completion) {
            if (completion || !std::isfinite(sample.completion->received_mono) ||
                sample.completion->received_mono > sample.monotonic_s ||
                sample.completion->received_mono < mono_anchor)
                return Error{ErrorCode::conflict, "Invalid remote completion chronology"};
            completion = std::move(sample.completion);
            last_contact = completion->received_mono;
            if (completion->response){
                result.pending_response = std::move(completion->response);
                result.pending_response_monotonic_s=completion->received_mono;
                auto receipt=addTime(virtual_anchor,completion->received_mono-mono_anchor,settings.max_time_s);
                if(auto* time=std::get_if<double>(&receipt))result.pending_response_virtual_s=*time;
            }
        }
        if (remote_stage == RemoteStage::configuration || remote_stage == RemoteStage::initial_observations) {
            if (!completion)
                return std::monostate{};
            if (completion->kind == EndpointKind::failed)
                return completion->error.value_or(Error{ErrorCode::session_fault, "Remote setup failed"});
            if (remote_stage == RemoteStage::configuration) {
                if (completion->kind != EndpointKind::configured || !endpoint->ready())
                    return Error{ErrorCode::not_ready, "Real remote initialization was not acknowledged"};
                completion.reset();
                SIM_CHECK(refresh());
                remote_stage = RemoteStage::initial_observations;
            } else {
                if (completion->kind != EndpointKind::observations)
                    return Error{ErrorCode::not_ready, "Initial observation readiness missing"};
                result.setup_elapsed_s = completion->received_mono - setup_started;
                anchorRemote(completion->received_mono);
                completion.reset();
                remote_stage = RemoteStage::idle;
                safePause();
            }
            return std::monostate{};
        }
        if (remote_stage == RemoteStage::closing) {
            if (!completion)
                return std::monostate{};
            if (completion->kind != EndpointKind::closed)
                return completion->error.value_or(
                    Error{ErrorCode::session_fault, "Remote graceful close failed"});
            stopped = true;
            return std::monostate{};
        }
        const double mono = completion ? completion->received_mono : sample.monotonic_s;
        auto mapped = addTime(virtual_anchor, mono - mono_anchor, settings.max_time_s);
        SIM_CHECK(mapped);
        const double target = std::get<double>(mapped);
        if (target < engine.now())
            return Error{ErrorCode::numeric, "Remote receipt would regress virtual time"};
        const double limit = settings.cutoff_s ? std::min(target, *settings.cutoff_s) : target;
        for (;;) {
            // Established physical order, then originals, then retry opportunities.
            if (engine.nextEventTime() && *engine.nextEventTime() == engine.now()) {
                SIM_CHECK(physicalFact());
                if (remote_stage == RemoteStage::idle && remote_step)
                    safePause();
                return std::monostate{};
            }
            if (source.releasedCount() < originals.size()) {
                const auto trip = source.releasedCount();
                const auto &original = originals[trip];
                const auto request = std::get<OnlineRequest>(allocationView(original));
                if (request.time_s == engine.now()) {
                    auto released = source.releaseNext(original.time_ms);
                    SIM_CHECK(released);
                    SIM_CHECK(result.registry.addAttempt(request, trip, settings.max_attempts));
                    SIM_CHECK(record(EventKind::request_created, trip, request.request_id));
                    SIM_CHECK(releaseRemote(request, trip));
                    return std::monostate{};
                }
            }
            auto retry = retryRemote();
            SIM_CHECK(retry);
            if (std::get<bool>(retry))
                return std::monostate{};
            if (settings.cutoff_s && target > *settings.cutoff_s && engine.now() == *settings.cutoff_s) {
                endpoint->stop();
                stopped = true;
                result.outcome = RunOutcome::cutoff;
                result.reason = "Remote cutoff; no further allocation dispatched";
                return std::monostate{};
            }
            if (remote_stage == RemoteStage::idle && !waiting.empty()) {
                in_flight = std::move(waiting.front());
                waiting.pop_front();
                anchorRemote(sample.monotonic_s);
                SIM_CHECK(refresh());
                remote_stage = RemoteStage::pre_observations;
                return std::monostate{};
            }
            auto next = engine.nextEventTime();
            if (source.releasedCount() < originals.size()) {
                const double creation =
                    std::get<OnlineRequest>(allocationView(originals[source.releasedCount()])).time_s;
                if (!next || creation < *next)
                    next = creation;
            }
            if (next && *next <= limit) {
                SIM_CHECK(engine.advanceTo(*next));
                continue;
            }
            if (remote_stage == RemoteStage::idle && !next) {
                const bool all_exited =
                    std::all_of(result.registry.trips().begin(), result.registry.trips().end(),
                                [](const PassengerTrip &trip) { return trip.exit_s.has_value(); });
                result.outcome = all_exited ? RunOutcome::completed : RunOutcome::quiescent;
                result.reason = all_exited ? "All original passengers completed physical exit (remote ETD)"
                                           : "Remote run quiescent with unfinished originals";
                SIM_CHECK(endpoint->close());
                remote_stage = RemoteStage::closing;
                return std::monostate{};
            }
            SIM_CHECK(engine.advanceTo(limit));
            if (settings.cutoff_s && target > *settings.cutoff_s) {
                endpoint->stop();
                stopped = true;
                result.outcome = RunOutcome::cutoff;
                result.reason = "Remote cutoff before further receipt application; obligations retained";
                return std::monostate{};
            }
            if (completion) {
                const auto kind = completion->kind;
                if (kind == EndpointKind::failed)
                    return completion->error.value_or(
                        Error{ErrorCode::session_fault, "Remote operation failed; decision may exist"});
                result.communication_delay_s += completion->received_mono - mono_anchor;
                if (remote_stage == RemoteStage::pre_observations && kind == EndpointKind::observations) {
                    completion.reset();
                    anchorRemote(sample.monotonic_s);
                    SIM_CHECK(endpoint->submit(in_flight->first));
                    remote_stage = RemoteStage::request;
                } else if (remote_stage == RemoteStage::request && kind == EndpointKind::response &&
                           result.pending_response) {
                    completion.reset();
                    SIM_CHECK(applyRemoteResponse());
                    anchorRemote(sample.monotonic_s);
                    remote_stage = RemoteStage::post_observations;
                } else if ((remote_stage == RemoteStage::post_observations ||
                            remote_stage == RemoteStage::idle_observations) &&
                           kind == EndpointKind::observations) {
                    const bool after_plan = remote_stage == RemoteStage::post_observations;
                    anchorRemote(completion->received_mono);
                    completion.reset();
                    if (remote_stage == RemoteStage::post_observations) {
                        in_flight.reset();
                        result.pending_response.reset();
                    result.pending_response_monotonic_s.reset();result.pending_response_virtual_s.reset();
                    }
                    remote_stage = RemoteStage::idle;
                    if (after_plan || !remote_step)
                        safePause();
                } else
                    return Error{ErrorCode::conflict, "Unexpected completion for remote operation"};
                return std::monostate{};
            }
            if (remote_stage == RemoteStage::idle && sample.monotonic_s - last_contact >= 2) {
                anchorRemote(sample.monotonic_s);
                SIM_CHECK(refresh());
                remote_stage = RemoteStage::idle_observations;
            }
            return std::monostate{};
        }
    }
    Result<void> action(){
        if(result.remote&&paused)return actionPausedRemote();
        if(result.remote)return actionRemote();
        for(;;){
            // Drain causally ordered committed physical facts, including legitimate zero durations.
            if(engine.nextEventTime()&&*engine.nextEventTime()==engine.now()){
                SIM_CHECK(physicalFact());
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
        auto evaluation=Evaluator::evaluate(result.registry,result.journal,engine.now(),evidence_intact&&(!result.remote||result.outcome==RunOutcome::completed));
        if(auto* error=std::get_if<Error>(&evaluation)){result.outcome=RunOutcome::failed;result.reason=error->message;result.evaluation.originals=originals.size();}
        else result.evaluation=std::get<Evaluation>(evaluation);
        for(const auto& e:config.building.elevators){auto state=engine.observe(e.id);SIM_CHECK(state);result.final_states.push_back(std::get<ElevatorState>(std::move(state)));}
        return std::monostate{};
    }
};
RunSession::RunSession(std::unique_ptr<State> state):state_(std::move(state)) {}
RunSession::~RunSession(){state_->endpoint->stop();}
Result<std::unique_ptr<RunSession>> RunSession::prepare(const SimulationConfig& c,const std::vector<Request>& r,const RunSettings& s,AllocationPolicy policy){
    try {auto state=std::make_unique<State>(c,r,s,policy);SIM_CHECK(state->initialize());return std::unique_ptr<RunSession>(new RunSession(std::move(state)));}
    catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Run preparation/report allocation failed; no complete result available"};}
}
Result<std::unique_ptr<RunSession>> RunSession::prepareRemote(std::string raw,const std::vector<Request>& originals,const RunSettings& settings,std::unique_ptr<AllocationEndpoint> endpoint){
    if(!endpoint||!endpoint->remote())return Error{ErrorCode::invalid_input,"Explicit remote endpoint required; ETD only"};
    if(raw.size()>8192||originals.size()>64)return Error{ErrorCode::resource_limit,"Remote profile admits 8192 config bytes and 64 original attempts; retries share history"};
    auto decoded=decodeConfig(raw);SIM_CHECK(decoded);
    if(std::get<SimulationConfig>(decoded).building.elevators.size()>4)return Error{ErrorCode::resource_limit,"Remote profile admits four elevators"};
    try {auto state=std::make_unique<State>(std::get<SimulationConfig>(decoded),originals,settings,AllocationPolicy::estimated_destination,std::move(endpoint),std::move(raw));SIM_CHECK(state->initialize());return std::unique_ptr<RunSession>(new RunSession(std::move(state)));}
    catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Remote run preparation storage failed"};}
}
void RunSession::pause(){if(!state_->stopped&&!state_->paused){
    if(state_->result.remote&&state_->remote_stage!=State::RemoteStage::idle)state_->pause_requested=true;
    else state_->paused=true;
    ++state_->sequence;
}}
void RunSession::resume(){if(!state_->stopped&&state_->paused){
    if(state_->result.remote&&state_->remote_step&&state_->pause_requested)return;
    if(state_->result.remote&&state_->remote_stage==State::RemoteStage::paused_observations){state_->resume_requested=true;++state_->sequence;return;}
    if(state_->result.remote&&state_->clock_started){auto sampled=state_->endpoint->sample();if(auto* value=std::get_if<EndpointSample>(&sampled))state_->anchorRemote(value->monotonic_s);}
    state_->paused=false;++state_->sequence;
}}
bool RunSession::terminal() const {return state_->stopped;}
bool RunSession::paused() const {return state_->paused;}
bool RunSession::remote() const {return state_->result.remote;}
double RunSession::now() const {return state_->engine.now();}
std::uint64_t RunSession::sequence() const {return state_->sequence;}
std::optional<double> RunSession::nextActionTime() const {
    if(state_->stopped)return std::nullopt;
    if(state_->result.remote)return state_->engine.now(); // Never lets GUI speed gate network completion polling.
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
Result<void> RunSession::perform(bool maintenance){
    if(state_->stopped||state_->consumed)return Error{ErrorCode::not_ready,"Run is terminal"};
    try {
        auto status=state_->action();
        if(auto* error=std::get_if<Error>(&status)){state_->result.outcome=RunOutcome::failed;state_->result.reason=error->message;state_->evidence_intact=false;state_->stopped=true;state_->endpoint->stop();}
    }catch(const std::bad_alloc&){state_->result.outcome=RunOutcome::failed;state_->result.reason="Physical run allocation failed; evidence may be incomplete";state_->evidence_intact=false;state_->stopped=true;state_->endpoint->stop();}
    if(!maintenance||state_->stopped||!state_->paused)++state_->sequence;
    if(state_->stopped){try {SIM_CHECK(state_->finish());}catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Run preparation/report allocation failed; no complete result available"};}}
    return std::monostate{};
}
Result<void> RunSession::advance(){if(state_->paused)return Error{ErrorCode::not_ready,"Session is paused"};return perform();}
Result<void> RunSession::singleStep(){if(!state_->paused)return Error{ErrorCode::not_ready,"Pause before single-step"};if(state_->result.remote){resume();state_->remote_step=true;state_->pause_requested=true;}return perform();}
Result<void> RunSession::maintenance(){if(!state_->result.remote||!state_->paused||(state_->remote_stage!=State::RemoteStage::idle&&state_->remote_stage!=State::RemoteStage::paused_observations))return Error{ErrorCode::not_ready,"Maintenance requires initialized paused remote session"};return perform(true);}
Result<void> RunSession::cancel(){
    if(state_->stopped)return Error{ErrorCode::not_ready,"Run is already terminal"};
    if(state_->result.remote){
        auto sampled=state_->endpoint->sample();
        if(auto* value=std::get_if<EndpointSample>(&sampled))if(value->completion&&value->completion->response&&state_->in_flight&&value->completion->response->request_id==state_->in_flight->first.request_id){
            state_->result.pending_response=std::move(value->completion->response); // Retain already observed choice, never assign/apply it.
            state_->result.pending_response_monotonic_s=value->completion->received_mono;
            auto receipt=addTime(state_->virtual_anchor,value->completion->received_mono-state_->mono_anchor,state_->settings.max_time_s);
            if(auto* time=std::get_if<double>(&receipt))state_->result.pending_response_virtual_s=*time;
        }
    }
    state_->endpoint->stop();state_->stopped=true;state_->result.outcome=RunOutcome::cancelled;state_->result.reason="Run cancelled with pending obligations retained";++state_->sequence;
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
        if(s.result.remote){
            view.remote=true;view.pause_pending=s.pause_requested;view.remote_port=s.endpoint->port();view.setup_elapsed_s=s.result.setup_elapsed_s;view.communication_delay_s=s.result.communication_delay_s;
            const char* stages[]={"Connecting/configuring remote ETD","Initial observation synchronization","Remote ETD ready (live 1x)","Pre-request observation synchronization","Pending remote ETD response","Post-plan observation synchronization","Closing remote session","Live observation maintenance","Paused observation maintenance"};
            view.allocation_status=stages[static_cast<unsigned>(s.remote_stage)];
            if(!s.stopped)view.status=s.pause_requested?"Pause pending":s.paused?"Paused":view.allocation_status;
        }
        view.reason=s.stopped?s.result.reason:"";view.building_name=s.config.building.name;view.min_floor=floors.at(0);view.max_floor=floors.at(floors.size()-1);
        const auto labels=std::min<std::uint64_t>(32,floors.size());for(std::uint64_t n=0;n<labels;++n)view.floor_labels.push_back(floors.at(labels==1?0:n*(floors.size()-1)/(labels-1)));
        for(const auto& e:s.config.building.elevators){auto display=s.engine.display(e.id);SIM_CHECK(display);view.elevators.push_back(std::get<ElevatorDisplay>(std::move(display)));}
        auto evaluation=Evaluator::evaluate(s.result.registry,s.result.journal,s.engine.now(),s.evidence_intact);SIM_CHECK(evaluation);view.evaluation=std::get<Evaluation>(evaluation);
        if(s.result.remote&&(!s.stopped||s.result.outcome!=RunOutcome::completed))view.evaluation.total_s.reset();
        view.released_originals=s.source.releasedCount();view.attempts=s.result.registry.attempts().size();view.failed_attempts=0;view.pending_retries=0;view.actual_stops=0;
        for(const auto& pair:s.result.registry.attempts())view.failed_attempts+=pair.second.stage==AttemptStage::failed;
        for(const auto& retry:s.pending)view.pending_retries+=retry.has_value();
        const auto& records=s.result.journal.records();
        view.journal_size=records.size();
        const RecordedEvent* last_response=nullptr;
        for(const auto& e:records){
            view.actual_stops+=e.kind==EventKind::actual_stop;
            if(e.kind==EventKind::response_received || e.kind==EventKind::remote_response_received)
                last_response=&e;
        }
        if(last_response){
            const auto& attempts=s.result.registry.attempts();
            const auto attempt=attempts.find(last_response->attempt_id);
            if(attempt!=attempts.end()){
                const auto& request=attempt->second.request;
                view.last_assignment=DisplayAssignment{request.request_id,last_response->elevator_id,request.src,request.dst};
            }
        }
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
