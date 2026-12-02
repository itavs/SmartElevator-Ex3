#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
#include <sstream>
#include <locale>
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
        const std::string golden="request_id,time_s,src,dst\n\"G3\",0.001,4,-1\n\"G6\",0.001,1,3\n\"G5\",0.002,-1,4\n\"G2\",0.004,2,4\n\"G4\",0.007,0,2\n\"G1\",0.009,-1,4\n";
        check(csv(config,{6,10})==golden);
        check(std::get<std::vector<Request>>(generateRequests(config,{1,1})).size()==1);
        auto other=config; other.seed="-123456789012345678901234567890"; check(a!=csv(other,{100,10000}));
        auto sparse=config; sparse.building.elevators.erase(sparse.building.elevators.begin());
        auto sparseRows=std::get<std::vector<Request>>(generateRequests(sparse,{100,7}));
        for(const auto& r:sparseRows) check(sparse.building.elevators[0].floors.contains(r.src) && sparse.building.elevators[0].floors.contains(r.dst));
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
        check(std::get<std::uint64_t>(parseHorizonMilliseconds("18446744073709551.614"))==std::numeric_limits<std::uint64_t>::max()-1);
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("18446744073709551.615")));
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("18446744073709552")));
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("0.0001")));
        check(std::holds_alternative<Error>(parseRequestCount("-1")));
        check(std::holds_alternative<Error>(parseRequestCount("18446744073709551616")));
        check(std::holds_alternative<Error>(parseRequestCount("1x")));
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("nan")));
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("-0.1")));
        check(std::holds_alternative<Error>(parseHorizonMilliseconds("1e3")));
        auto extreme=config;
        extreme.building.floors={true,-1000000000000ll,1000000000000ll,{}};
        for(auto& e:extreme.building.elevators) {e.floors=extreme.building.floors;e.initial_floor=0;}
        check(std::get<std::vector<Request>>(generateRequests(extreme,{200,1})).size()==200);
        extreme.building.floors={true,std::numeric_limits<Floor>::min(),std::numeric_limits<Floor>::min()+1,{}};
        for(auto& e:extreme.building.elevators) {e.floors=extreme.building.floors;e.initial_floor=e.floors.min;}
        check(std::get<std::vector<Request>>(generateRequests(extreme,{20,1})).size()==20);
        extreme.building.elevators[0].floors={false,0,0,{}};
        check(std::holds_alternative<Error>(generateRequests(extreme,{1,0})));
        std::vector<Request> bad={{"A",1,0,1},{"B",0,0,1}};
        check(std::holds_alternative<Error>(requestsCsv(bad)));
        bad={{"A",0,0,1},{"A",0,1,0}};
        check(std::holds_alternative<Error>(requestsCsv(bad)));
        bad={{"A",0,0,0}}; check(std::holds_alternative<Error>(requestsCsv(bad)));
        bad={{"\xff",0,0,1}}; check(std::holds_alternative<Error>(requestsCsv(bad)));
        std::vector<Request> quoted={{u8"Q\",\n\u05d0",2,-1,0}};
        auto escaped=std::get<std::string>(requestsCsv(quoted));
        check(escaped.find(u8"\"Q\"\",\n\u05d0\",0.002,-1,0\n")!=std::string::npos);
        std::ostringstream broken; broken.setstate(std::ios::badbit);
        check(std::holds_alternative<Error>(writeRequestsCsv(broken,{})));
        struct Comma : std::numpunct<char> { char do_decimal_point() const override {return ',';} };
        auto oldLocale=std::locale(); std::locale::global(std::locale(oldLocale,new Comma));
        check(csv(config,{6,10})==golden); std::locale::global(oldLocale);
        for(auto& e:config.building.elevators) { e.floors={false,0,0,{0}}; e.initial_floor=0; }
        check(std::holds_alternative<Error>(generateRequests(config,{1,0})));
        check(csv(config,{0,0})=="request_id,time_s,src,dst\n");
        std::cout<<"deterministic generator checks passed\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
