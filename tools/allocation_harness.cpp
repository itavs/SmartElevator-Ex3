#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/local_allocation.hpp"
#include "smartelevator/scenario_source.hpp"
#include <iostream>
#include <stdexcept>
using namespace smartelevator;
namespace {
template<class T> void require(const T& result){if(auto* error=std::get_if<Error>(&result))throw std::runtime_error(error->message);}
CoreLimits limits(){return {128,10000,10000,1000000,100000};}
Response run(LocalAllocationAdapter& endpoint,const OnlineRequest& request){
    auto submitted=endpoint.submit(request);require(submitted);auto output=endpoint.poll();require(output);
    auto response=std::get<std::optional<Response>>(output);if(!response)throw std::runtime_error("Missing local response");return *response;
}
}
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("Usage: allocation_harness CONFIG.json");
    std::cout<<"NONPHYSICAL controlled harness: synthetic queues are not scheduler acceptance or service evidence.\n";
    auto loaded=loadConfig(argv[1]);require(loaded);const auto& config=std::get<SimulationConfig>(loaded);
    auto generated=generateRequests(config,{2,1000});require(generated);
    ScenarioSource source(2);auto prepared=source.load(std::get<std::vector<Request>>(generated),config);require(prepared);
    LocalAllocationAdapter endpoint(AllocationPolicy::estimated_destination,limits());auto configured=endpoint.configure(config);require(configured);
    auto refresh=[&](const Response* accepted,const OnlineRequest* request){
        for(const auto& e:config.building.elevators){
            std::vector<Floor> queue;
            if(accepted&&accepted->elevator_id==e.id)queue={request->src,request->dst};
            auto observed=endpoint.observe({e.id,0,e.initial_floor,queue,std::nullopt,std::nullopt});require(observed);
        }
    };
    refresh(nullptr,nullptr);
    auto released=source.releaseNext(source.originalCohort()[0].time_ms);require(released);auto first=*std::get<std::optional<OnlineRequest>>(released);
    auto a=run(endpoint,first);std::cout<<a.request_id<<" -> "<<a.elevator_id<<"; released="<<source.releasedCount()<<"/2\n";
    if(run(endpoint,first).elevator_id!=a.elevator_id)throw std::runtime_error("Replay changed choice");
    auto contradiction=first;std::swap(contradiction.src,contradiction.dst);auto conflict=endpoint.submit(contradiction);
    if(!std::holds_alternative<Error>(conflict)||std::get<Error>(conflict).code!=ErrorCode::conflict)throw std::runtime_error("Conflict was not rejected");
    refresh(&a,&first); // Explicitly controlled fresh profile; no physical plan or pickup happened.
    released=source.releaseNext(source.originalCohort()[1].time_ms);require(released);auto next=*std::get<std::optional<OnlineRequest>>(released);
    auto b=run(endpoint,next);std::cout<<b.request_id<<" -> "<<b.elevator_id<<"; replay/conflict/refresh verified\n";
    ElevatorSpec car{"A",{true,0,10,{}},4,500,5,1,1,1,1,{1,0,0}};auto second=car;second.id="B";second.initial_floor=0;
    SimulationConfig demonstration{"1",{"Synthetic policy comparison",std::nullopt,car.floors,std::nullopt,{car,second}}};
    for(auto policy:{AllocationPolicy::estimated_destination,AllocationPolicy::nearest_source}){
        LocalAllocationAdapter comparison(policy,limits());require(comparison.configure(demonstration));
        require(comparison.observe({"A",0,4,{10},std::nullopt,std::nullopt}));require(comparison.observe({"B",0,0,{},std::nullopt,std::nullopt}));
        auto chosen=run(comparison,{"comparison",0,5,0});auto expected=policy==AllocationPolicy::estimated_destination?"B":"A";
        if(chosen.elevator_id!=expected)throw std::runtime_error("Unexpected policy comparison");
        std::cout<<(policy==AllocationPolicy::estimated_destination?"ETD: ":"nearest-source: ")<<chosen.elevator_id<<'\n';
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
