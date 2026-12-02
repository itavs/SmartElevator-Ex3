#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include <cstdio>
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
        // C11 exclusive creation avoids the exists-then-truncate race in C++17 streams.
        auto* out=std::fopen(argv[4],"wbx");
        if(!out) { std::cerr<<"Cannot create output exclusively (existing path or I/O failure)\n"; return 2; }
        const auto& bytes=std::get<std::string>(csv);
        auto written=std::fwrite(bytes.data(),1,bytes.size(),out);
        auto closed=std::fclose(out);
        if(written!=bytes.size() || closed!=0) { std::cerr<<"Cannot write complete output\n"; return 2; }
        std::cout<<"Generated "<<std::get<std::vector<Request>>(generated).size()<<" original requests\n";
    } catch(const std::exception& e) { std::cerr<<"Generation failed: "<<e.what()<<'\n'; return 2; }
}
