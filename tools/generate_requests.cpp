#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/csv_file.hpp"
#include <iostream>

using namespace smartelevator;
int main(int argc,char** argv) {
    try {
        if(argc!=5) { std::cerr<<"Usage: generate_requests CONFIG.json COUNT HORIZON_SECONDS OUTPUT.csv\n"; return 2; }
        auto config=loadConfig(argv[1]); auto count=parseRequestCount(argv[2]); auto horizon=parseHorizonMilliseconds(argv[3]);
        for(const auto* error:{std::get_if<Error>(&config),std::get_if<Error>(&count),std::get_if<Error>(&horizon)})
            if(error) { std::cerr<<error->message<<'\n'; return 2; }
        auto generated=generateRequests(std::get<SimulationConfig>(config),{std::get<std::uint64_t>(count),std::get<std::uint64_t>(horizon)});
        if(auto* e=std::get_if<Error>(&generated)) { std::cerr<<e->message<<'\n'; return 2; }
        auto csv=requestsCsv(std::get<std::vector<Request>>(generated));
        if(auto* e=std::get_if<Error>(&csv)) { std::cerr<<e->message<<'\n'; return 2; }
        auto written=publishCsvBytes(std::filesystem::u8path(argv[4]),std::get<std::string>(csv),
                                     CsvPublication::native_no_replace);
        if(auto* e=std::get_if<Error>(&written)){std::cerr<<e->message<<'\n';return 2;}
        std::cout<<"Generated "<<std::get<std::vector<Request>>(generated).size()<<" original requests\n";
    } catch(const std::exception& e) { std::cerr<<"Generation failed: "<<e.what()<<'\n'; return 2; }
}
