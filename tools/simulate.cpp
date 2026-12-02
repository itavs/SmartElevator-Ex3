#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/run_coordinator.hpp"
#include <iomanip>
#include <iostream>
#include <locale>
using namespace smartelevator;
int main(int argc,char** argv){
    if(argc!=6){std::cerr<<"Usage: simulate CONFIG.json COUNT HORIZON_SECONDS PASSENGER_KG etd|nearest|both\n";return 2;}
    auto config=loadConfig(argv[1]);auto count=parseRequestCount(argv[2]);auto horizon=parseHorizonMilliseconds(argv[3]);
    auto fail=[](const auto& result){if(auto* error=std::get_if<Error>(&result)){std::cerr<<error->message<<'\n';return true;}return false;};
    if(fail(config)||fail(count)||fail(horizon))return 2;
    double weight=0;try{std::size_t used=0;weight=std::stod(argv[4],&used);if(used!=std::string(argv[4]).size())return 2;}catch(const std::exception&){return 2;}
    RunSettings settings{weight};auto valid=validateRunSettings(settings);if(fail(valid))return 2;
    auto originals=generateRequests(std::get<SimulationConfig>(config),{std::get<std::uint64_t>(count),std::get<std::uint64_t>(horizon)});if(fail(originals))return 2;
    const std::string selected=argv[5];if(selected!="etd"&&selected!="nearest"&&selected!="both")return 2;
    std::cout.imbue(std::locale::classic());std::cout<<std::setprecision(17);int exit_code=0;
    for(auto policy:{AllocationPolicy::estimated_destination,AllocationPolicy::nearest_source}){
        if((selected=="etd"&&policy==AllocationPolicy::nearest_source)||(selected=="nearest"&&policy==AllocationPolicy::estimated_destination))continue;
        auto run=RunCoordinator::run(std::get<SimulationConfig>(config),std::get<std::vector<Request>>(originals),settings,policy);if(fail(run))return 2;
        const auto& result=std::get<RunResult>(run);std::size_t stops=0,failed=0,exits=0;
        for(const auto& event:result.journal.records()){stops+=event.kind==EventKind::actual_stop;failed+=event.kind==EventKind::pickup_failed;exits+=event.kind==EventKind::physical_exit;}
        std::cout<<(policy==AllocationPolicy::estimated_destination?"ETD":"nearest-source")<<": originals="<<result.evaluation.originals<<" completed="<<result.evaluation.completed<<" physical_exits="<<exits<<" stops="<<stops<<" failed_pickups="<<failed<<" virtual_end_s="<<result.finished_s;
        if(result.evaluation.total_s)std::cout<<" total_call_to_destination_s="<<*result.evaluation.total_s;else {std::cout<<" INCOMPLETE partial_sum_s="<<result.evaluation.partial_sum_s;exit_code=1;}
        std::cout<<"\n"<<result.reason<<"\n";if(result.outcome!=RunOutcome::completed)exit_code=1;
    }
    return exit_code;
}
