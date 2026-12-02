#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
using namespace smartelevator;
void check(bool b) { if(!b) throw std::runtime_error("generator check failed"); }
std::string csv(const SimulationConfig& c,GenerationSettings s) {
    auto r=generateRequests(c,s); check(std::holds_alternative<std::vector<Request>>(r));
    return std::get<std::string>(requestsCsv(std::get<std::vector<Request>>(r)));
}
int main(int argc,char** argv) {
    try {
        check(argc==2); auto loaded=loadConfig(argv[1]); auto config=std::get<SimulationConfig>(loaded);
        auto a=csv(config,{100,10000}); check(a==csv(config,{100,10000}));
        auto other=config; other.seed="-123456789012345678901234567890"; check(a!=csv(other,{100,10000}));
        check(csv(config,{0,0})=="request_id,time_s,src,dst\n");
        auto result=generateRequests(config,{1000,0}); check(std::holds_alternative<std::vector<Request>>(result));
        std::set<std::string> ids;
        for(const auto& r:std::get<std::vector<Request>>(result)) {
            check(r.time_ms==0 && r.src!=r.dst && ids.insert(r.request_id).second);
            bool eligible=false; for(const auto& e:config.building.elevators) eligible|=e.floors.contains(r.src)&&e.floors.contains(r.dst);
            check(eligible);
        }
        check(std::holds_alternative<Error>(generateRequests(config,{maxGeneratedRequests+1,0})));
        check(std::holds_alternative<Error>(generateRequests(config,{1,std::numeric_limits<std::uint64_t>::max()})));
        check(std::get<std::uint64_t>(parseHorizonMilliseconds("1.002"))==1002);
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("18446744073709552")));
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("0.0001")));
        check(std::holds_alternative<Error>(parseRequestCount("-1")));
        for(auto& e:config.building.elevators) { e.floors={false,0,0,{0}}; e.initial_floor=0; }
        check(std::holds_alternative<Error>(generateRequests(config,{1,0})));
        check(csv(config,{0,0})=="request_id,time_s,src,dst\n");
        std::cout<<"deterministic generator checks passed\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
