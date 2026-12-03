#include "smartelevator/output_csv.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>

namespace smartelevator {
namespace {
Error rejected(const std::string& reason) { return {ErrorCode::conflict,"Export precondition: "+reason}; }
std::string quoted(const std::string& value) {
    std::string out="\"";
    for(char c:value) { if(c=='\"')out+='\"'; out+=c; }
    return out+'\"';
}
struct AttemptEvidence {
    const RequestAttempt* attempt=nullptr;
    unsigned stage=0; // creation, release, computation, receipt, plan, pickup, boarding, destination, exit
    double receipt=0,pickup=0,destination=0,exit=0,last_occurred=0;
};
struct Visit {
    std::string attempt;
    Floor floor=0;
    unsigned phase=0; // 0 closed, 1 moving, 2 stopped, 3 open, 4 serving, 5 service complete
    double opened=0;
};
struct Row { double time; unsigned event; const RequestAttempt* attempt; };
Result<std::size_t> writeBytes(std::ostream& out,const std::string& bytes) {
    try {out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));out.flush();}
    catch(const std::ios_base::failure&){return Error{ErrorCode::io,"CSV stream write/flush failed"};}
    if(!out)return Error{ErrorCode::io,"CSV stream write/flush failed"};
    return bytes.size();
}
Result<std::string> construct(const RunResult& run) {
    for(const auto& e:run.journal.records()) {
        if(e.kind==EventKind::pickup_failed)return rejected("failed pickup cannot supply three truthful rows (C-02/C-03)");
        if(e.kind==EventKind::infeasible_trip)return rejected("physically infeasible original passenger");
    }
    if(run.outcome!=RunOutcome::completed)return rejected("run is not physically completed (cancelled, cutoff, failed or unfinished)");
    if(run.pending_response)return rejected("unresolved final allocation");
    if(!std::isfinite(run.finished_s)||run.finished_s<0)return rejected("invalid run end time");
    const auto& trips=run.registry.trips();const auto& attempts=run.registry.attempts();
    if(attempts.size()!=trips.size())return rejected("every original must have exactly one complete attempt; retry history is not representable");
    std::set<std::string> originals,cars;
    for(const auto& state:run.final_states) {
        if(state.elevator_id.empty()||!validUtf8Text(state.elevator_id)||!cars.insert(state.elevator_id).second||
           !state.queue.empty()||state.time_s!=run.finished_s||
           (state.persons&&*state.persons!=0)||(state.load_kg&&*state.load_kg!=0))return rejected("invalid/nonquiescent final elevator states");
    }
    if(cars.empty())return rejected("missing final elevator states");
    std::vector<bool> matched(trips.size(),false);
    std::map<std::string,AttemptEvidence> evidence;
    for(const auto& pair:attempts) {
        const auto& a=pair.second;
        if(a.trip>=trips.size()||matched[a.trip])return rejected("attempt/cohort identity mismatch");
        const auto& t=trips[a.trip];auto view=allocationView(t.original);
        if(std::holds_alternative<Error>(view))return rejected("unsupported original request time");
        const auto& original=std::get<OnlineRequest>(view);
        if(pair.first!=a.request.request_id||pair.first!=original.request_id||pair.first.empty()||!validUtf8Text(pair.first)||
           a.request.src==a.request.dst||a.request.src!=original.src||a.request.dst!=original.dst||a.request.time_s!=original.time_s||
           !originals.insert(original.request_id).second||a.stage!=AttemptStage::exited||!a.elevator||!cars.count(*a.elevator)||
           t.infeasible||!t.destination_s||!t.exit_s)return rejected("incomplete or inconsistent original/attempt/assignment");
        matched[a.trip]=true;evidence.emplace(pair.first,AttemptEvidence{&a});
    }
    std::map<std::string,Visit> visits;
    std::uint64_t physical_id=0;double observed=0,physical_time=0;
    std::size_t stops=0,covered=0;
    std::vector<Row> rows;
    for(const auto& e:run.journal.records()) {
        const bool physical=e.kind>=EventKind::motion_started&&e.kind<=EventKind::doors_closed;
        if(!std::isfinite(e.occurred_s)||!std::isfinite(e.observed_s)||e.occurred_s<0||e.observed_s<e.occurred_s||
           e.observed_s<observed||e.observed_s>run.finished_s||physical!=(e.physical_id!=0))return rejected("invalid journal timestamp/source");
        observed=e.observed_s;
        if(physical) {
            if(e.physical_id!=++physical_id||e.occurred_s<physical_time)return rejected("missing/duplicated/out-of-order physical evidence");
            physical_time=e.occurred_s;
        }
        auto found=evidence.find(e.attempt_id);
        if(found==evidence.end()||!e.trip||*e.trip!=found->second.attempt->trip)return rejected("journal event has no matching original attempt");
        auto& a=found->second;const auto& request=a.attempt->request;
        const bool assigned=e.kind==EventKind::response_received||e.kind==EventKind::remote_response_received||e.kind==EventKind::plan_accepted||physical;
        if((assigned&&e.elevator_id!=*a.attempt->elevator)||(!assigned&&!e.elevator_id.empty()))return rejected("event elevator conflicts with final assignment");
        if(e.occurred_s<request.time_s||e.occurred_s<a.last_occurred)return rejected("event precedes request or regresses attempt chronology");
        a.last_occurred=e.occurred_s;
        if(!physical) {
            unsigned expected=0,next=0;
            switch(e.kind) {
            case EventKind::request_created:expected=0;next=1;if(e.occurred_s!=request.time_s)return rejected("creation time mismatch");break;
            case EventKind::request_released:expected=1;next=2;break;
            case EventKind::allocation_computed:if(run.remote)return rejected("remote computation time is not observable");expected=2;next=3;break;
            case EventKind::response_received:if(run.remote)return rejected("remote receipt requires explicit provenance");expected=3;next=4;a.receipt=e.observed_s;rows.push_back({request.time_s,0,a.attempt});break;
            case EventKind::remote_response_received:if(!run.remote)return rejected("remote receipt lacks remote run provenance");expected=2;next=4;a.receipt=e.observed_s;rows.push_back({request.time_s,0,a.attempt});break;
            case EventKind::plan_accepted:expected=4;next=5;if(e.occurred_s<a.receipt)return rejected("plan precedes response receipt");break;
            default:return rejected("unsupported/incomplete orchestration evidence");
            }
            if(a.stage!=expected||e.floor!=request.src)return rejected("duplicated or out-of-order orchestration evidence");
            a.stage=next;continue;
        }
        if(a.stage<5||e.occurred_s<a.receipt)return rejected("physical service precedes accepted allocation");
        auto& visit=visits[e.elevator_id];
        if(e.kind==EventKind::motion_started) {
            if(visit.phase!=0)return rejected("movement overlaps an unclosed stop");
            visit={e.attempt_id,0,1,0};continue;
        }
        if(e.kind==EventKind::actual_stop) {
            if(visit.phase>1||(visit.phase==1&&visit.attempt!=e.attempt_id))return rejected("overlapping/mismatched physical stops");
            visit={e.attempt_id,e.floor,2,0};++stops;continue;
        }
        if(visit.attempt!=e.attempt_id||visit.floor!=e.floor)return rejected("service is not correlated with its actual stop");
        switch(e.kind) {
        case EventKind::doors_open:
            if(visit.phase!=2)return rejected("door opening lacks one actual stop");
            visit.phase=3;visit.opened=e.occurred_s;break;
        case EventKind::pickup:
        case EventKind::destination_complete: {
            const bool pickup=e.kind==EventKind::pickup;
            if(visit.phase!=3||e.occurred_s!=visit.opened||e.floor!=(pickup?request.src:request.dst)||a.stage!=(pickup?5u:7u))
                return rejected("service event lacks matching doors/attempt chronology");
            if(pickup){a.pickup=e.occurred_s;a.stage=6;}else{a.destination=e.occurred_s;a.stage=8;}
            rows.push_back({e.occurred_s,pickup?1u:2u,a.attempt});visit.phase=4;++covered;break;
        }
        case EventKind::boarding_complete:
        case EventKind::physical_exit: {
            const bool boarding=e.kind==EventKind::boarding_complete;
            if(visit.phase!=4||a.stage!=(boarding?6u:8u)||e.floor!=(boarding?request.src:request.dst))return rejected("boarding/exit evidence inconsistent");
            if(boarding)a.stage=7;else{a.stage=9;a.exit=e.occurred_s;}
            visit.phase=5;break;
        }
        case EventKind::doors_closed:
            if(visit.phase!=5)return rejected("stop closed before successful service completed");
            visit.phase=0;break;
        default:return rejected("unsupported physical evidence");
        }
    }
    if(stops!=covered||rows.size()!=attempts.size()*3)return rejected("every stop and three rows per attempt must be covered");
    for(const auto& v:visits)if(v.second.phase!=0)return rejected("unfinished stop/movement");
    for(const auto& pair:evidence) {
        const auto& a=pair.second;const auto& t=trips[a.attempt->trip];
        if(a.stage!=9||a.destination!=*t.destination_s||a.exit!=*t.exit_s)return rejected("registry completion differs from authoritative evidence");
    }
    auto evaluation=Evaluator::evaluate(run.registry,run.journal,run.finished_s);
    if(auto* error=std::get_if<Error>(&evaluation))return *error;
    const auto& score=std::get<Evaluation>(evaluation);
    if(!score.total_s||run.evaluation.total_s!=score.total_s||run.evaluation.originals!=score.originals||
       run.evaluation.completed!=score.completed||run.evaluation.infeasible!=score.infeasible||run.evaluation.partial_sum_s!=score.partial_sum_s)
        return rejected("complete original-cohort evaluation cannot be reconciled");
    std::sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){
        if(a.time!=b.time)return a.time<b.time;
        if(a.attempt->request.request_id!=b.attempt->request.request_id)return byteLess(a.attempt->request.request_id,b.attempt->request.request_id);
        return a.event<b.event;
    });
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(std::numeric_limits<double>::max_digits10);
    out<<"request_id,time_s,src,dst,elevator_id,event,floor\n";
    constexpr const char* names[]={"ASSIGN","PICKUP","DROPOFF"};
    for(const auto& row:rows) {
        const auto& r=row.attempt->request;
        out<<quoted(r.request_id)<<','<<row.time<<','<<r.src<<','<<r.dst<<','<<quoted(*row.attempt->elevator)<<','<<names[row.event]<<','<<(row.event==2?r.dst:r.src)<<'\n';
    }
    if(!out)return Error{ErrorCode::io,"CSV construction failed"};
    return out.str();
}
struct Staging {
    std::filesystem::path directory,payload;
    ~Staging(){std::error_code ignored;if(!payload.empty())std::filesystem::remove(payload,ignored);if(!directory.empty())std::filesystem::remove(directory,ignored);}
};
}
Result<std::string> outputCsv(const RunResult& run) {
    try{return construct(run);}catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"CSV export memory exhausted"};}
}
Result<std::size_t> writeOutputCsv(std::ostream& out,const RunResult& run) {
    auto csv=outputCsv(run);if(auto* e=std::get_if<Error>(&csv))return *e;
    return writeBytes(out,std::get<std::string>(csv));
}
Result<std::size_t> publishOutputCsv(const std::filesystem::path& destination,const RunResult& run) {
    auto csv=outputCsv(run);if(auto* e=std::get_if<Error>(&csv))return *e;
    try {
        if(destination.empty()||destination.filename().empty())return Error{ErrorCode::io,"Invalid CSV destination"};
        const auto parent=destination.has_parent_path()?destination.parent_path():std::filesystem::path(".");
        Staging staging;static std::atomic<std::uint64_t> serial{0};
        for(unsigned retry=0;retry<64;++retry) {
            auto candidate=parent/(".elevator-export-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(serial++));
            std::error_code ec;
            if(std::filesystem::create_directory(candidate,ec)){staging.directory=std::move(candidate);break;}
            if(ec)return Error{ErrorCode::io,"Cannot create CSV staging directory: "+ec.message()};
        }
        if(staging.directory.empty())return Error{ErrorCode::io,"CSV staging names exhausted"};
        staging.payload=staging.directory/"payload";
        const auto& bytes=std::get<std::string>(csv);
        std::ofstream out(staging.payload,std::ios::binary|std::ios::out);
        auto written=writeBytes(out,bytes);if(auto* error=std::get_if<Error>(&written))return *error;
        out.close();if(!out)return Error{ErrorCode::io,"CSV staging close failed"};
        std::error_code ec;std::filesystem::create_hard_link(staging.payload,destination,ec);
        if(ec)return Error{ErrorCode::io,"Cannot publish CSV without replacement (existing target or unsupported/I/O path): "+ec.message()};
        return bytes.size();
    }catch(const std::filesystem::filesystem_error& e){return Error{ErrorCode::io,"CSV filesystem failure: "+std::string(e.what())};}
    catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"CSV publication memory exhausted"};}
}
} // namespace smartelevator
