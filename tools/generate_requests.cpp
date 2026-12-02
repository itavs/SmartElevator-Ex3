#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include <filesystem>
#include <fstream>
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
        // Refuse existing targets, including the input. No silent overwrite of user work.
        if(std::filesystem::exists(argv[4])) { std::cerr<<"Output already exists; choose a new path\n"; return 2; }
        std::ofstream out(argv[4],std::ios::binary);
        const auto& bytes=std::get<std::string>(csv); out.write(bytes.data(),std::streamsize(bytes.size())); out.close();
        if(!out) { std::cerr<<"Cannot write output\n"; return 2; }
        std::cout<<"Generated "<<std::get<std::vector<Request>>(generated).size()<<" original requests\n";
    } catch(const std::exception& e) { std::cerr<<"Generation failed: "<<e.what()<<'\n'; return 2; }
}
