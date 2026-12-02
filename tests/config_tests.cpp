#include "smartelevator/config.hpp"
#include <iostream>
#include <stdexcept>
#include <fstream>
#include <functional>
#include <sstream>
#include "json.hpp"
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
        std::ifstream input(argv[1]); std::stringstream buffer; buffer<<input.rdbuf();
        auto original=nlohmann::json::parse(buffer.str());
        std::size_t cases=0;
        auto probe=[&](const std::string& label,const std::function<void(nlohmann::json&)>& edit,bool valid) {
            auto fixture=original; edit(fixture); auto result=decodeConfig(fixture.dump());
            if(std::holds_alternative<SimulationConfig>(result)!=valid) throw std::runtime_error(label);
            ++cases;
        };
        for(const auto* key:{"seed","building"}) probe(std::string("missing ")+key,[&](auto& j){j.erase(key);},false);
        for(const auto* key:{"name","floors","elevators"}) probe(std::string("missing building ")+key,[&](auto& j){j["building"].erase(key);},false);
        for(const auto* key:{"id","floors","initial_floor","max_weight_kg","max_persons","door_open_s","door_close_s","max_speed_floors_per_s","acceleration_floors_per_s2","boarding_time_s"})
            probe(std::string("missing elevator ")+key,[&](auto& j){j["building"]["elevators"][0].erase(key);},false);
        for(const auto* key:{"mean","std","min"}) probe(std::string("missing boarding ")+key,[&](auto& j){j["building"]["elevators"][0]["boarding_time_s"].erase(key);},false);
        for(const auto* path:{"","/building","/building/metadata","/building/floors","/building/elevators/0","/building/elevators/0/floors","/building/elevators/0/boarding_time_s"})
            probe(std::string("closed object ")+path,[&](auto& j){j[nlohmann::json::json_pointer(path)]["extra"]=1;},false);
        probe("optional absent",[](auto& j){j["building"].erase("metadata");j["building"].erase("address");},true);
        probe("empty metadata",[](auto& j){j["building"]["metadata"]=nlohmann::json::object();},true);
        probe("null optional",[](auto& j){j["building"]["metadata"]=nullptr;},false);
        probe("negative seed",[](auto& j){j["seed"]=-12;},true);
        probe("boolean seed",[](auto& j){j["seed"]=true;},false);
        probe("fractional seed",[](auto& j){j["seed"]=1.5;},false);
        probe("integral decimal seed",[](auto& j){j["seed"]=1.0;},true);
        probe("empty name",[](auto& j){j["building"]["name"]="";},false);
        probe("empty fleet",[](auto& j){j["building"]["elevators"]=nlohmann::json::array();},false);
        probe("duplicate IDs",[](auto& j){j["building"]["elevators"][1]["id"]="Cedar";},false);
        probe("reversed range",[](auto& j){j["building"]["floors"]["min"]=7;},false);
        probe("outside initial",[](auto& j){j["building"]["elevators"][1]["initial_floor"]=1;},false);
        probe("outside service",[](auto& j){j["building"]["elevators"][1]["floors"].push_back(7);},false);
        probe("outside lobby",[](auto& j){j["building"]["metadata"]["lobby_floor"]=7;},false);
        probe("duplicate floor",[](auto& j){j["building"]["elevators"][1]["floors"].push_back(0);},false);
        probe("empty floor list",[](auto& j){j["building"]["elevators"][1]["floors"]=nlohmann::json::array();},false);
        probe("fractional floor",[](auto& j){j["building"]["elevators"][1]["floors"].push_back(1.5);},false);
        probe("unsorted floor list",[](auto& j){j["building"]["elevators"][1]["floors"]={6,4,2,0,-1};},true);
        probe("sparse building",[](auto& j){j["building"]["floors"]={-1,0,1,2,3,4,5,6};},true);
        probe("negative occupants",[](auto& j){j["building"]["metadata"]["occupants"]=-1;},false);
        probe("unknown building type",[](auto& j){j["building"]["metadata"]["building_type"]="school";},false);
        for(const auto* key:{"max_weight_kg","max_persons","max_speed_floors_per_s","acceleration_floors_per_s2"})
            probe(std::string("positive ")+key,[&](auto& j){j["building"]["elevators"][0][key]=0;},false);
        for(const auto* key:{"door_open_s","door_close_s"}) {
            probe(std::string("zero ")+key,[&](auto& j){j["building"]["elevators"][0][key]=0;},true);
            probe(std::string("negative ")+key,[&](auto& j){j["building"]["elevators"][0][key]=-1;},false);
        }
        for(const auto* key:{"mean","std","min"}) probe(std::string("negative boarding ")+key,[&](auto& j){j["building"]["elevators"][0]["boarding_time_s"][key]=-1;},false);
        probe("clamp above mean",[](auto& j){j["building"]["elevators"][0]["boarding_time_s"]["min"]=2;},false);
        auto raw=buffer.str();
        auto withSeed=[&](std::string seed) { auto s=raw; auto start=s.find("73129"); s.replace(start,5,seed); return decodeConfig(s); };
        check(std::get<SimulationConfig>(withSeed("-123456789012345678901234567890123456789" )).seed=="-123456789012345678901234567890123456789");
        check(std::get<SimulationConfig>(withSeed("12300e-2")).seed=="123");
        check(std::get<SimulationConfig>(withSeed("-0.00e2")).seed=="0");
        check(std::holds_alternative<Error>(withSeed("1e400")));
        check(std::holds_alternative<Error>(decodeConfig(std::string(1024*1024+1,' '))));
        auto precise=raw; auto mean=precise.find("\"mean\": 1.1"); precise.replace(mean,11,"\"mean\": 0.19999999999999999999");
        check(std::holds_alternative<Error>(decodeConfig(precise)));
        check(std::holds_alternative<Error>(loadConfig("this-configuration-does-not-exist.json")));
        std::cout<<cases<<" configuration mutation cases plus exact-seed/resource checks passed\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
