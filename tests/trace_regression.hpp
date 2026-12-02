#pragma once
#include "simulation_test_support.hpp"
#include "simulation_trace.hpp"
#include <cfenv>

namespace simulation_test {
// This is an environment selector, never a test-result-based fallback. Unknown kits
// still run structural references, lifecycle audits and exact same-build comparisons.
inline bool publishedWindowsTraceProfile(){
#if defined(_WIN64) && defined(_UCRT) && defined(__MINGW64__) && \
    defined(__GNUC__) && __GNUC__ == 16 && __GNUC_MINOR__ == 2 && __GNUC_PATCHLEVEL__ == 0 && \
    defined(__GLIBCXX__) && __GLIBCXX__ == 20260807 && \
    defined(__FLT_EVAL_METHOD__) && __FLT_EVAL_METHOD__ == 0 && !defined(__FAST_MATH__)
    return std::fegetround()==FE_TONEAREST && std::numeric_limits<double>::digits==53 &&
           std::numeric_limits<long double>::digits==64;
#else
    return false;
#endif
}

// Only discrete identities/order/relationships are serialized here. No decimal
// floating values, sampled service durations or math-library results enter this oracle.
inline std::string structuralTrace(const smartelevator::RunResult& r){
    std::ostringstream s;s.imbue(std::locale::classic());
    s<<int(r.outcome)<<'|'<<r.evaluation.originals<<'|'<<r.evaluation.completed<<'|'<<r.evaluation.infeasible<<'|'<<bool(r.evaluation.total_s)<<'\n';
    for(const auto& e:r.journal.records())s<<int(e.kind)<<'|'<<e.physical_id<<'|'<<(e.trip?std::to_string(*e.trip):"-")<<'|'<<e.attempt_id<<'|'<<e.elevator_id<<'|'<<e.floor<<'\n';
    for(const auto& p:r.registry.trips())s<<p.original.request_id<<'|'<<p.original.time_ms<<'|'<<p.original.src<<'|'<<p.original.dst<<'|'<<p.infeasible<<'|'<<bool(p.destination_s)<<'|'<<bool(p.exit_s)<<'\n';
    for(const auto& pair:r.registry.attempts()){const auto& a=pair.second;s<<pair.first<<'|'<<a.trip<<'|'<<a.request.src<<'|'<<a.request.dst<<'|'<<int(a.stage)<<'|'<<(a.elevator?*a.elevator:"-")<<'\n';}
    for(const auto& e:r.final_states){s<<e.elevator_id<<'|'<<e.floor<<'|';for(auto f:e.queue)s<<f<<',';s<<'|'<<(e.persons?std::to_string(*e.persons):"-")<<'\n';}
    if(r.pending_response)s<<r.pending_response->request_id<<'|'<<r.pending_response->elevator_id;
    return s.str();
}

struct TraceReference {
    std::uint64_t windows_numeric,discrete;
    smartelevator::RunOutcome outcome;
    std::size_t stops,completed,attempts;
};

inline void auditTrace(const smartelevator::RunResult& r,const std::vector<smartelevator::Request>& originals,const TraceReference& expected){
    using namespace smartelevator;
    check(r.outcome==expected.outcome,"Reference terminal outcome");
    check(r.registry.trips().size()==originals.size()&&r.evaluation.originals==originals.size(),"Reference fixed original cohort");
    check(r.evaluation.completed==expected.completed&&r.registry.attempts().size()==expected.attempts,"Reference destinations and Request-attempt count");
    std::map<std::string,AttemptStage> stages;
    std::vector<std::optional<double>> destinations(originals.size()),exits(originals.size());
    double observed=0;std::uint64_t physical=0;std::size_t stops=0,infeasible=0;
    for(const auto& e:r.journal.records()){
        check(std::isfinite(e.occurred_s)&&std::isfinite(e.observed_s)&&e.occurred_s>=0&&e.observed_s>=e.occurred_s&&e.observed_s>=observed&&e.observed_s<=r.finished_s,"Finite chronological observed physical evidence");
        observed=e.observed_s;
        if(e.physical_id)check(e.physical_id==++physical,"Contiguous physical event identities");
        stops+=e.kind==EventKind::actual_stop;
        if(!e.trip){check(e.kind==EventKind::run_incomplete,"Only terminal evidence lacks a passenger");continue;}
        check(*e.trip<originals.size(),"Evidence refers to original cohort");
        const auto found=r.registry.attempts().find(e.attempt_id);check(found!=r.registry.attempts().end(),"Evidence refers to retained Request attempt");
        const auto& a=found->second;const auto& original=originals[*e.trip];
        check(a.trip==*e.trip&&a.request.src==original.src&&a.request.dst==original.dst,"Attempt preserves logical passenger and endpoints");
        check(a.request.time_s>=static_cast<double>(original.time_ms)/1000.0&&e.occurred_s>=a.request.time_s,"Attempt and evidence preserve original chronology");
        if(e.kind==EventKind::request_created){check(stages.emplace(e.attempt_id,AttemptStage::pending).second,"Exactly one creation per Request attempt");continue;}
        auto stage=stages.find(e.attempt_id);check(stage!=stages.end(),"Creation precedes other attempt evidence");
        if(e.kind==EventKind::request_released){check(stage->second==AttemptStage::pending,"Release follows creation once");stage->second=AttemptStage::released;}
        if(e.kind==EventKind::allocation_computed)check(stage->second==AttemptStage::released,"Allocation computation follows release");
        if(e.kind==EventKind::response_received){check(stage->second==AttemptStage::released&&a.elevator==e.elevator_id,"One final assignment after release");stage->second=AttemptStage::assigned;}
        if(e.kind==EventKind::plan_accepted)check(stage->second==AttemptStage::assigned&&a.elevator==e.elevator_id,"Accepted plan follows final assignment");
        if(e.physical_id){check(a.elevator==e.elevator_id,"Physical fact belongs to final assigned elevator");}
        auto transition=[&](AttemptStage before,AttemptStage after){check(stage->second==before,"Independent lifecycle transition audit");stage->second=after;};
        switch(e.kind){
        case EventKind::actual_stop:check((stage->second==AttemptStage::assigned&&e.floor==original.src)||(stage->second==AttemptStage::onboard&&e.floor==original.dst),"Actual source/destination stop matches passenger stage");break;
        case EventKind::pickup:check(e.floor==original.src,"Pickup at source");transition(AttemptStage::assigned,AttemptStage::entering);break;
        case EventKind::boarding_complete:transition(AttemptStage::entering,AttemptStage::onboard);break;
        case EventKind::destination_complete:check(e.floor==original.dst&&!destinations[*e.trip],"One original destination at target");transition(AttemptStage::onboard,AttemptStage::completed);destinations[*e.trip]=e.occurred_s;break;
        case EventKind::physical_exit:check(destinations[*e.trip]&&e.occurred_s>=*destinations[*e.trip]&&!exits[*e.trip],"Exit follows measured completion once");transition(AttemptStage::completed,AttemptStage::exited);exits[*e.trip]=e.occurred_s;break;
        case EventKind::pickup_failed:check(e.floor==original.src,"Failure at source");transition(AttemptStage::assigned,AttemptStage::failed);break;
        case EventKind::infeasible_trip:check(stage->second==AttemptStage::released&&r.registry.trips()[*e.trip].infeasible,"Infeasibility is explicit without fabricated assignment");++infeasible;break;
        default:break;
        }
    }
    check(stops==expected.stops,"Reference actual stop count");
    for(const auto& pair:r.registry.attempts())check(stages.at(pair.first)==pair.second.stage,"Evidence reproduces final attempt lifecycle");
    double sum=0;std::size_t completed=0;
    for(std::size_t i=0;i<originals.size();++i){
        const auto& p=r.registry.trips()[i];const auto& o=originals[i];
        check(p.original.request_id==o.request_id&&p.original.time_ms==o.time_ms&&p.original.src==o.src&&p.original.dst==o.dst,"Unchanged original identity and exact call clock");
        check(p.destination_s==destinations[i]&&p.exit_s==exits[i],"Registry completion and exit equal actual evidence exactly");
        if(destinations[i]){
            const long double duration=static_cast<long double>(*destinations[i])-static_cast<long double>(o.time_ms)/1000.0L;
            check(duration>=0,"Nonnegative original-call duration");sum+=static_cast<double>(duration);++completed;
        }
    }
    check(completed==r.evaluation.completed&&infeasible==r.evaluation.infeasible&&sum==r.evaluation.partial_sum_s,"Exact evidence-derived original-cohort evaluation consistency");
    check(bool(r.evaluation.total_s)==(completed==originals.size()&&infeasible==0),"No silent omission of incomplete/infeasible originals");
    if(r.evaluation.total_s)check(*r.evaluation.total_s==sum,"Exact complete-cohort sum from original clocks");
    if(r.outcome==RunOutcome::completed)for(const auto& state:r.final_states)check(state.queue.empty()&&state.persons==0&&state.load_kg==0,"Completed execution is physically quiescent");
}
} // namespace simulation_test
