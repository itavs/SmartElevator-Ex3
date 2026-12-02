#include "simulation_test_support.hpp"
#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/run_coordinator.hpp"
#include <iomanip>
#include <sstream>
using namespace smartelevator;using namespace simulation_test;
namespace {
RunResult run(const SimulationConfig& c,const std::vector<Request>& r,RunSettings s={70},AllocationPolicy p=AllocationPolicy::estimated_destination){auto result=RunCoordinator::run(c,r,s,p);good(result);return std::get<RunResult>(std::move(result));}
std::string trace(const RunResult& r){std::ostringstream s;s<<std::setprecision(17);for(const auto& e:r.journal.records())s<<int(e.kind)<<'|'<<e.occurred_s<<'|'<<e.observed_s<<'|'<<e.physical_id<<'|'<<(e.trip?std::to_string(*e.trip):"-")<<'|'<<e.attempt_id<<'|'<<e.elevator_id<<'|'<<e.floor<<'\n';return s.str();}
std::size_t events(const RunResult& r,EventKind k){return std::count_if(r.journal.records().begin(),r.journal.records().end(),[&](const RecordedEvent& e){return e.kind==k;});}
void audit(const RunResult& r){double time=0;std::uint64_t id=0;for(const auto& e:r.journal.records()){check(e.observed_s>=time&&e.observed_s>=e.occurred_s,"Causal evidence ordering");time=e.observed_s;if(e.physical_id)check(e.physical_id==++id,"Unique ordered physical evidence");}check(r.registry.trips().size()==r.evaluation.originals,"Fixed original cohort");}
}
int main(int argc,char** argv){try{
    auto c=config();c.building.elevators.resize(1);
    {
        auto result=run(c,{{"R",0,0,2}});check(result.outcome==RunOutcome::completed,"Single physical run completes");close(*result.evaluation.total_s,7);close(result.finished_s,9);check(events(result,EventKind::actual_stop)==2&&events(result,EventKind::physical_exit)==1,"Real stop/exit evidence");audit(result);
        const auto& trip=result.registry.trips()[0];close(*trip.destination_s,7);close(*trip.exit_s,8);check(result.registry.attempts().at("R").elevator=="A","Final assignment retained");
        auto cutoff=Evaluator::evaluate(result.registry,result.journal,6.999);good(cutoff);check(!std::get<Evaluation>(cutoff).total_s,"No future completion at cutoff");
        auto stopped=run(c,{{"R",0,0,2}},RunSettings{70,1000,100,100,1e9,7.5});check(stopped.outcome==RunOutcome::cutoff,"Cutoff before physical exit");check(stopped.evaluation.total_s.has_value()&&!stopped.registry.trips()[0].exit_s,"Destination objective distinct from unfinished physical exit");
        stopped=run(c,{{"R",0,0,2}},RunSettings{70,1000,100,100,1e9,0});check(stopped.outcome==RunOutcome::cutoff&&!stopped.evaluation.total_s,"Cutoff includes causal time-zero work, no future success");
    }
    {
        auto result=run(c,{{"R",0,0,2},{"S",500,0,1}});close(*result.evaluation.total_s,24.5);check(result.registry.trips()[1].original.time_ms==500,"Original exact time retained");audit(result);
        auto tied=run(c,{{"A",0,0,1},{"B",0,0,1},{"C",0,0,1}});check(tied.outcome==RunOutcome::completed,"Simultaneous originals complete");
        std::vector<std::string> exposure;for(const auto& e:tied.journal.records())if(e.kind==EventKind::request_released)exposure.push_back(e.attempt_id);
        check(exposure==std::vector<std::string>({"A","B","C"}),"Canonical individual exposure");check(events(tied,EventKind::actual_stop)==6,"No implicit stop merging");
        auto empty=run(c,{});check(empty.evaluation.originals==0&&empty.evaluation.total_s==0,"Explicit empty cohort");
    }
    {
        auto light=c;light.building.elevators[0].max_weight_kg=50;auto infeasible=run(light,{{"R",0,0,1}});
        check(infeasible.outcome==RunOutcome::quiescent&&infeasible.evaluation.infeasible==1&&!infeasible.evaluation.total_s,"Physical infeasibility is not contract-invalid or success");
        check(events(infeasible,EventKind::pickup)==0&&infeasible.registry.trips().size()==1,"No fabricated service or cohort omission");
        auto exhausted=run(c,{{"R",0,0,1}},RunSettings{70,3,100,100});check(exhausted.outcome==RunOutcome::failed&&!exhausted.evaluation.total_s,"Evidence resource failure cannot certify objective");
        check(exhausted.pending_response&&exhausted.pending_response->elevator_id=="A","Evidence failure preserves received final allocation outside incomplete journal");
        auto rejected=run(c,{{"R",0,0,1}},RunSettings{70,1000,100,1});check(rejected.outcome==RunOutcome::failed&&rejected.registry.attempts().at("R").elevator=="A","Plan failure retains final allocation and obligation");
    }
    {
        auto q=config();q.building.elevators[0].max_weight_kg=50;q.building.elevators[1].max_persons=1;
        auto result=run(q,{{"R",0,0,1},{"S",0,5,0},{"T",2500,2,3}},{70},AllocationPolicy::nearest_source);
        check(events(result,EventKind::pickup_failed)>0,"Actual failed pickup occurred");
        check(result.registry.trips()[0].destination_s.has_value(),"Pending original eventually served by alternate car after physical exit");
        check(result.registry.trips()[0].original.time_ms==0,"Retry retains original clock");
        std::size_t r_attempts=0;bool other=false;
        for(const auto& pair:result.registry.attempts())if(pair.second.trip==0){++r_attempts;if(pair.second.elevator=="B")other=true;}
        check(r_attempts>=2&&other,"New attempt ID and final per-attempt recovery");
        check(result.evaluation.originals==3&&result.registry.attempts().size()>3,"Failed retries are not extra passengers");
        check(result.outcome==RunOutcome::quiescent&&!result.evaluation.total_s,"Unchanged failed state terminates explicitly incomplete");
        check(result.registry.attempts().size()<20,"No same-state retry loop or arbitrary 100-attempt rule");audit(result);
        auto collision=run(q,{{"R",0,0,1},{"S",0,5,0},{"T",2500,2,3},{"Retry1",100000,5,0}},{70},AllocationPolicy::nearest_source);
        check(collision.registry.attempts().at("Retry1").trip==3,"Private reservation prevents retry/future-original ID collision");
        bool later_release=false;
        for(const auto& e:result.journal.records())if(e.kind==EventKind::request_released){const auto& attempt=result.registry.attempts().at(e.attempt_id);if(e.occurred_s>attempt.request.time_s)later_release=true;}
        check(later_release,"Retry creation and causally later release remain distinct");
    }
    {
        auto a=run(c,{{"R",0,0,1}}),b=run(c,{{"R",0,0,1},{"Later",100000,2,3}});
        auto first=[](const RunResult& r){for(const auto& e:r.journal.records())if(e.kind==EventKind::response_received)return e.elevator_id;return std::string{};};
        check(first(a)==first(b),"Future suffix does not alter current choice");
        bad(RunCoordinator::run(c,{{"R",0,0,0}},{70},AllocationPolicy::estimated_destination));
        bad(RunCoordinator::run(c,{{"R",0,0,1},{"R",1,0,1}},{70},AllocationPolicy::estimated_destination));
        bad(RunCoordinator::run(c,{{"R",1000000000001ull,0,1}},{70},AllocationPolicy::estimated_destination));
        bad(RunCoordinator::run(c,{{"R",0,0,1}},{0},AllocationPolicy::estimated_destination));
        auto tiny=c;tiny.building.elevators[0].door_open_s=1e-12;
        bad(RunCoordinator::run(tiny,{{"R",0,0,1}},{70},AllocationPolicy::estimated_destination));
        tiny=c;tiny.building.elevators[0].boarding_time_s={1e-12,0,0};
        bad(RunCoordinator::run(tiny,{{"R",0,0,1}},{70},AllocationPolicy::estimated_destination));
    }
    check(argc==2,"Config path required");auto loaded=loadConfig(argv[1]);good(loaded);auto example=std::get<SimulationConfig>(loaded);
    for(unsigned seed=1;seed<=30;++seed){
        example.seed=std::to_string(seed);auto generated=generateRequests(example,{20,seed%3?10000ull:0ull});good(generated);const auto originals=std::get<std::vector<Request>>(generated);
        auto etd=run(example,originals),repeat=run(example,originals),baseline=run(example,originals,{70},AllocationPolicy::nearest_source);
        check(etd.outcome==RunOutcome::completed&&baseline.outcome==RunOutcome::completed,"Representative physical scenarios complete");
        check(trace(etd)==trace(repeat)&&etd.evaluation.total_s==repeat.evaluation.total_s,"Reproducible event trace and complete-cohort metrics");
        for(std::size_t i=0;i<originals.size();++i)check(etd.registry.trips()[i].latent==baseline.registry.trips()[i].latent&&etd.registry.trips()[i].weight_kg==baseline.registry.trips()[i].weight_kg,"Same private passengers across policy comparison");
        check(events(etd,EventKind::actual_stop)==40&&events(etd,EventKind::destination_complete)==20,"Every actual visit and destination evidenced");audit(etd);audit(baseline);
    }
    std::cout<<assertions<<" coordinator/evaluator assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
