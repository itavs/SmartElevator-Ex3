#include "smartelevator/config.hpp"
#include "simulation_input.hpp"
#include "smartelevator/run_coordinator.hpp"
#include "smartelevator/output_csv.hpp"
#include <iomanip>
#include <iostream>
#include <locale>
using namespace smartelevator;
int main(int argc,char** argv) try {
    if(argc!=6&&argc!=8){
        std::cerr<<"Usage: simulate CONFIG.json (COUNT HORIZON_SECONDS | --requests INPUT.csv) "
                   "PASSENGER_KG etd|nearest|both [--output OUTPUT.csv]\n";
        return 2;
    }
    if(argc==8&&(std::string(argv[6])!="--output"||std::string(argv[5])=="both")){
        std::cerr<<"Export requires --output PATH and one policy (etd or nearest), not both\n";return 2;
    }
    auto fail=[](const auto& result){if(auto* error=std::get_if<Error>(&result)){std::cerr<<error->message<<'\n';return true;}return false;};
    const auto paths=simulationArgumentPaths(argc,argv);
    auto raw=readSimulationConfig(paths[1],1024*1024);
    if(fail(raw))return 2;
    auto config=decodeConfig(std::get<std::string>(raw));
    if(fail(config))return 2;
    double weight=0;try{std::size_t used=0;weight=std::stod(argv[4],&used);if(used!=std::string(argv[4]).size())return 2;}catch(const std::exception&){return 2;}
    RunSettings settings{weight};auto valid=validateRunSettings(settings);if(fail(valid))return 2;
    const std::string selected=argv[5];if(selected!="etd"&&selected!="nearest"&&selected!="both")return 2;
    auto originals=loadSimulationInput(std::get<SimulationConfig>(config),argv[2],paths[3],settings.max_attempts);
    if(fail(originals))return 2;
    std::cout.imbue(std::locale::classic());std::cout<<std::setprecision(17);int exit_code=0;
    for(auto policy:{AllocationPolicy::estimated_destination,AllocationPolicy::nearest_source}){
        if((selected=="etd"&&policy==AllocationPolicy::nearest_source)||(selected=="nearest"&&policy==AllocationPolicy::estimated_destination))continue;
        auto run=RunCoordinator::run(std::get<SimulationConfig>(config),std::get<std::vector<Request>>(originals),settings,policy);if(fail(run))return 2;
        const auto& result=std::get<RunResult>(run);std::size_t stops=0,failed=0,exits=0;
        for(const auto& event:result.journal.records()){stops+=event.kind==EventKind::actual_stop;failed+=event.kind==EventKind::pickup_failed;exits+=event.kind==EventKind::physical_exit;}
        std::cout<<(policy==AllocationPolicy::estimated_destination?"ETD":"nearest-source")<<": originals="<<result.evaluation.originals<<" completed="<<result.evaluation.completed<<" physical_exits="<<exits<<" stops="<<stops<<" failed_pickups="<<failed<<" virtual_end_s="<<result.finished_s;
        if(result.evaluation.total_s)std::cout<<" total_call_to_destination_s="<<*result.evaluation.total_s;else {std::cout<<" INCOMPLETE partial_sum_s="<<result.evaluation.partial_sum_s;exit_code=1;}
        std::cout<<"\n"<<result.reason<<"\n";if(result.outcome!=RunOutcome::completed)exit_code=1;
        if(argc==8){
            try {auto exported=publishOutputCsv(paths[7],result);if(fail(exported))return 2;std::cout<<"Exported "<<std::get<std::size_t>(exported)<<" bytes\n";}
            catch(const std::exception& e){std::cerr<<"CSV export failed: "<<e.what()<<'\n';return 2;}
        }
    }
    return exit_code;
} catch(const std::exception& e){
    std::cerr<<"Simulation failed: "<<e.what()<<'\n';
    return 2;
}
