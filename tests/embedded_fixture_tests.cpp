#include "../esp32/main/allocation_fixture.hpp"
#include <iostream>
#include <stdexcept>
using namespace smartelevator;
namespace {
std::size_t assertions=0;
void check(bool value,const char* message){++assertions;if(!value)throw std::runtime_error(message);}
void good(const Result<void>& result){check(!std::holds_alternative<Error>(result),"Unexpected core error");}
std::string choose(AllocationPolicy policy,SimulationConfig config,ElevatorState a,ElevatorState b,OnlineRequest request) {
    AllocationEngine core(policy,embedded_fixture::limits);good(core.initialize(config));
    good(core.observe(a));good(core.observe(b));auto response=core.allocate(request);
    check(std::holds_alternative<Response>(response),"Expected real allocation");
    check(std::get<Response>(response).request_id==request.request_id,"Request correlation");
    return std::get<Response>(response).elevator_id;
}
}
int main(){try {
    auto fixture=embedded_fixture::exercise();check(std::holds_alternative<Response>(fixture),"Primary embedded fixture failed on host");
    check(std::get<Response>(fixture).request_id=="Fixture1"&&std::get<Response>(fixture).elevator_id=="A","Primary reference response");
    auto c=embedded_fixture::configuration();c.building.elevators[0].initial_floor=4;c.building.elevators[1].initial_floor=0;
    const ElevatorState a{"A",0,4,{10},std::nullopt,std::nullopt},b{"B",0,0,{},std::nullopt,std::nullopt};
    check(choose(AllocationPolicy::estimated_destination,c,a,b,{"Queue",0,5,0})=="B","Unambiguous ETD queue reference");
    check(choose(AllocationPolicy::nearest_source,c,a,b,{"Queue",0,5,0})=="A","Separate nearest-source reference");
    c=embedded_fixture::configuration();c.building.elevators[1].initial_floor=0;
    const ElevatorState idle_a{"A",0,0,{},std::nullopt,std::nullopt},idle_b{"B",0,0,{},std::nullopt,std::nullopt};
    check(choose(AllocationPolicy::estimated_destination,c,idle_a,idle_b,{"Tie",0,0,100})=="A","Exact tie uses elevator ID");
    c.building.elevators[1].max_speed_floors_per_s=1+1e-10;
    check(choose(AllocationPolicy::estimated_destination,c,idle_a,idle_b,{"Near",0,0,100})=="B","Close-score host reference, no epsilon tie");
    c=embedded_fixture::configuration();c.building.elevators[1].initial_floor=0;
    AllocationEngine bounded(AllocationPolicy::estimated_destination,embedded_fixture::limits);good(bounded.initialize(c));
    for(std::size_t i=0;i<embedded_fixture::limits.history_entries;++i){
        // Controlled core observations only, not evidence of physical plan acceptance.
        good(bounded.observe(idle_a));good(bounded.observe(idle_b));
        check(std::holds_alternative<Response>(bounded.allocate({"Budget"+std::to_string(i),0,0,2})),"Admitted diagnostic history");
    }
    auto exhausted=bounded.allocate({"Overflow",0,0,2});
    check(std::holds_alternative<Error>(exhausted)&&std::get<Error>(exhausted).code==ErrorCode::resource_limit,"Explicit profile resource rejection");
    check(bounded.historySize()==64,"No silent decision eviction");
    auto retained=bounded.allocate({"Budget0",0,0,2});
    check(std::holds_alternative<Response>(retained)&&std::get<Response>(retained).elevator_id=="A","Old final choice survives resource rejection");
    std::cout<<assertions<<" embedded-fixture host reference assertions passed; no ESP32 execution claimed\n";
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
