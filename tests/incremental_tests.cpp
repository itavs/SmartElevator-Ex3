#include "simulation_test_support.hpp"
#include "trace_regression.hpp"
#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
using namespace smartelevator;using namespace simulation_test;
namespace {
bool windows_reference=false;
std::unique_ptr<RunSession> prepare(const SimulationConfig& c,const std::vector<Request>& originals,RunSettings settings,AllocationPolicy policy){auto p=RunSession::prepare(c,originals,settings,policy);good(p);return std::move(std::get<std::unique_ptr<RunSession>>(p));}
void verify(const SimulationConfig& c,const std::vector<Request>& r,RunSettings settings,AllocationPolicy policy,TraceReference expected){
    auto complete=RunCoordinator::run(c,r,settings,policy);good(complete);const auto reference=fullTrace(std::get<RunResult>(complete));
    const auto& result=std::get<RunResult>(complete);
    check(traceDigest(structuralTrace(result))==expected.discrete,"Published 8B discrete event/identity/order reference changed");
    auditTrace(result,r,expected);
    if(windows_reference)check(traceDigest(reference)==expected.windows_numeric,"Verified Windows/UCRT64 8B numeric fingerprint changed");
    for(std::size_t batch:{1u,7u,64u}){
        auto session=prepare(c,r,settings,policy);check(session->paused()&&!session->terminal()&&!session->finalResult(),"Prepared session starts paused");
        bad(session->advance());bad(session->takeResult());const double initial=session->now();session->pause();close(session->now(),initial);
        std::size_t steps=0;
        while(!session->terminal()){
            session->resume();bad(session->singleStep());
            for(std::size_t i=0;i<batch&&!session->terminal();++i){const auto seq=session->sequence();good(session->advance());check(session->sequence()>seq,"Monotonic step generation");check(++steps<100000,"Bounded incremental execution");}
            session->pause();const double time=session->now();if(!session->terminal()){bad(session->advance());close(session->now(),time);good(session->singleStep());}
        }
        check(fullTrace(*session->finalResult())==reference,"Incremental/batched/paused evidence is byte-identical to full execution");
        bad(session->singleStep());bad(session->advance());bad(session->cancel());good(session->takeResult());bad(session->takeResult());
    }
}
}
int main(int argc,char** argv){try{
    check(argc==2||(argc==3&&std::string(argv[2])=="--portable"),"Configuration path and optional --portable test mode required");
    windows_reference=argc==2&&publishedWindowsTraceProfile();
    std::cout<<(windows_reference?"Verified Windows/UCRT64 numeric references: 6; ":"Portable profile (no cross-toolchain numeric golden claim); ")<<"discrete references: 6; exact same-build traces and lifecycle audits always active\n";
    auto loaded=loadConfig(argv[1]);good(loaded);auto c=std::get<SimulationConfig>(loaded);auto generated=generateRequests(c,{20,30000});good(generated);auto r=std::get<std::vector<Request>>(generated);
    verify(c,r,{70},AllocationPolicy::estimated_destination,{8785888004754602722ull,2515464571560993035ull,RunOutcome::completed,40,20,20});
    verify(c,r,{70},AllocationPolicy::nearest_source,{7319825215843750936ull,10886419297313210080ull,RunOutcome::completed,40,20,20});
    auto q=config();q.building.elevators[0].max_weight_kg=50;q.building.elevators[1].max_persons=1;
    verify(q,{{"R",0,0,1},{"S",0,5,0},{"T",2500,2,3}},{70},AllocationPolicy::nearest_source,{15365523845814527548ull,5998540508565605003ull,RunOutcome::quiescent,8,2,7});
    verify(c,r,RunSettings{70,1000000,100000,200000,1e9,7.5},AllocationPolicy::estimated_destination,{12730509150073751130ull,10370824148969358271ull,RunOutcome::cutoff,2,0,4});
    verify(c,r,{10000},AllocationPolicy::estimated_destination,{11740050331647792388ull,13456181458570064244ull,RunOutcome::quiescent,0,0,20});
    verify(c,{}, {70},AllocationPolicy::estimated_destination,{18049929811075721951ull,15582701428748027133ull,RunOutcome::completed,0,0,0});
    auto session=prepare(c,r,{70},AllocationPolicy::estimated_destination);good(session->cancel());check(session->finalResult()->outcome==RunOutcome::cancelled&&!session->finalResult()->evaluation.total_s,"Cancel before first original remains incomplete");close(session->now(),0);
    auto single=config();single.building.elevators.resize(1);session=prepare(single,{{"R",0,0,2}},{70},AllocationPolicy::estimated_destination);
    while(session->now()<7)good(session->singleStep());
    good(session->cancel());check(!session->finalResult()->registry.trips()[0].exit_s,"Cancel during exit invents no exit");
    auto copied=r;auto owned=prepare(c,copied,{70},AllocationPolicy::estimated_destination);copied.clear();session=std::move(owned);session->resume();while(!session->terminal())good(session->advance());check(session->finalResult()->evaluation.originals==20,"Session owns its input lifetime");
    std::cout<<assertions<<" incremental equivalence/control assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
