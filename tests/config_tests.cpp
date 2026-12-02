#include "smartelevator/config.hpp"
#include <iostream>
#include <stdexcept>
using namespace smartelevator;
void check(bool b) { if(!b) throw std::runtime_error("config test failed"); }
int main(int argc,char** argv) {
    try {
        check(argc==2);
        auto c=loadConfig(argv[1]); check(std::holds_alternative<SimulationConfig>(c));
        const auto& v=std::get<SimulationConfig>(c);
        check(v.seed=="73129" && v.building.elevators.size()==2);
        check(v.building.floors.at(0)==-1 && v.building.floors.at(7)==6);
        check(std::get<std::string>(canonicalInteger("-123456789012345678901234567890"))=="-123456789012345678901234567890");
        check(std::get<std::string>(canonicalInteger("12300e-2"))=="123");
        check(std::holds_alternative<Error>(canonicalInteger("1.25")));
        check(std::holds_alternative<Error>(decodeConfig("{}")));
        check(std::holds_alternative<Error>(decodeConfig("{\"seed\":1,\"seed\":2}")));
        std::cout<<"configuration foundation checks passed\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
