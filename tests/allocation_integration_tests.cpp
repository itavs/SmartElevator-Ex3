#include "smartelevator/config.hpp"
#include "smartelevator/generator.hpp"
#include "smartelevator/local_allocation.hpp"
#include "smartelevator/scenario_source.hpp"
#include <iostream>
#include <stdexcept>
using namespace smartelevator;
namespace {
std::size_t assertions=0;
void check(bool b,const char* label){++assertions;if(!b)throw std::runtime_error(label);}
template<class T> void good(const T& r){check(!std::holds_alternative<Error>(r),"unexpected error");}
template<class T> void bad(const T& r,ErrorCode code){check(std::holds_alternative<Error>(r)&&std::get<Error>(r).code==code,"wrong error");}
CoreLimits limits(){return {100,10000,10000,1000000,10000};}
void refresh(LocalAllocationAdapter& endpoint,const SimulationConfig& c,const Response* accepted=nullptr,const OnlineRequest* request=nullptr){
    // Synthetic complete observations only: no actual service or plan acceptance is asserted.
    for(const auto& e:c.building.elevators){
        std::vector<Floor> queue;
        if(accepted&&accepted->elevator_id==e.id)queue={request->src,request->dst};
        good(endpoint.observe({e.id,0,e.initial_floor,queue,std::nullopt,std::nullopt}));
    }
}
Response receive(LocalAllocationAdapter& endpoint,const OnlineRequest& r){
    good(endpoint.submit(r));auto result=endpoint.poll();good(result);
    check(std::get<std::optional<Response>>(result).has_value(),"missing response");
    return *std::get<std::optional<Response>>(result);
}
std::string firstChoice(const SimulationConfig& c,const std::vector<Request>& originals){
    ScenarioSource source(100);good(source.load(originals,c));
    LocalAllocationAdapter endpoint(AllocationPolicy::estimated_destination,limits());
    good(endpoint.configure(c));refresh(endpoint,c);
    auto release=source.releaseNext(originals.front().time_ms);good(release);
    check(source.releasedCount()==1,"individual release");
    return receive(endpoint,*std::get<std::optional<OnlineRequest>>(release)).elevator_id;
}
}
int main(int argc,char** argv){try{
    check(argc==2,"configuration path required");auto loaded=loadConfig(argv[1]);good(loaded);auto c=std::get<SimulationConfig>(loaded);
    auto generated=generateRequests(c,{6,1000});good(generated);auto originals=std::get<std::vector<Request>>(generated);
    {
        LocalAllocationAdapter endpoint(AllocationPolicy::estimated_destination,limits());
        check(!std::get<bool>(endpoint.isReady()),"unconfigured readiness");
        bad(endpoint.submit({"early",0,0,2}),ErrorCode::not_ready);
        auto invalid=c;invalid.building.elevators[0].door_open_s=-1;
        bad(endpoint.configure(invalid),ErrorCode::invalid_input);check(!std::get<bool>(endpoint.isReady()),"invalid configuration cannot establish readiness");
        good(endpoint.configure(c));check(std::get<bool>(endpoint.isReady()),"local initialization completed");
        bad(endpoint.submit({"early",0,0,2}),ErrorCode::not_ready);refresh(endpoint,c);
        OnlineRequest r{"early",0,0,2};good(endpoint.submit(r));
        bad(endpoint.submit(r),ErrorCode::not_ready);auto output=endpoint.poll();good(output);auto response=*std::get<std::optional<Response>>(output);
        check(!std::get<std::optional<Response>>(endpoint.poll()),"poll consumes only adapter response");
        check(receive(endpoint,r).elevator_id==response.elevator_id,"final replay");
        bad(endpoint.submit({"early",0,0,4}),ErrorCode::conflict);
        bad(endpoint.submit({"retry-new-id",0,0,2}),ErrorCode::not_ready);
        refresh(endpoint,c,&response,&r);good(endpoint.submit({"retry-new-id",0,0,2}));good(endpoint.poll());
    }
    {
        ScenarioSource source(100);bad(source.releaseNext(0),ErrorCode::not_ready);good(source.load(originals,c));
        bad(source.load(originals,c),ErrorCode::conflict);
        for(std::size_t i=0;i<originals.size();++i){
            auto release=source.releaseNext(originals[i].time_ms);good(release);auto r=*std::get<std::optional<OnlineRequest>>(release);
            check(r.request_id==originals[i].request_id&&r.time_s==static_cast<double>(originals[i].time_ms)/1000.0,"canonical release and original timestamp");
        }
        check(source.originalCohort().size()==originals.size(),"complete immutable original cohort");
        check(!std::get<std::optional<OnlineRequest>>(source.releaseNext(1000)),"cohort exhausted");
        bad(source.releaseNext(999),ErrorCode::invalid_input);
        ScenarioSource empty(0);good(empty.load({},c));check(!std::get<std::optional<OnlineRequest>>(empty.releaseNext(0)),"empty cohort explicit");
    }
    {
        auto sourceFloor=originals[0].src,dest=originals[0].dst;
        std::vector<Request> tied{{"A",1,sourceFloor,dest},{"B",1,sourceFloor,dest},{"C",2,sourceFloor,dest}};
        ScenarioSource source(3);good(source.load(tied,c));
        check(!std::get<std::optional<OnlineRequest>>(source.releaseNext(0)),"future remains hidden");
        check(std::get<std::optional<OnlineRequest>>(source.releaseNext(1))->request_id=="A","equal-time first");
        check(std::get<std::optional<OnlineRequest>>(source.releaseNext(1))->request_id=="B","equal-time second");
        check(!std::get<std::optional<OnlineRequest>>(source.releaseNext(1)),"later original hidden");
        auto suffix=tied;suffix[1]={"Z",900,dest,sourceFloor};suffix.resize(2);
        check(firstChoice(c,tied)==firstChoice(c,suffix),"future suffix noninterference");
        auto otherSeed=c;otherSeed.seed="987654321";
        check(firstChoice(c,tied)==firstChoice(otherSeed,tied),"seed cannot predict future demand");
        ScenarioSource invalid(3);auto duplicate=tied;duplicate[1].request_id="A";
        check(std::holds_alternative<Error>(invalid.load(duplicate,c)),"duplicate originals rejected as whole cohort");
        auto reversed=tied;std::swap(reversed[0],reversed[1]);bad(invalid.load(reversed,c),ErrorCode::invalid_input);
        auto wide=tied;wide[2].time_ms=4503599627370496ull;bad(invalid.load(wide,c),ErrorCode::unsupported_domain);
        auto same=tied;same[0].dst=same[0].src;bad(invalid.load(same,c),ErrorCode::invalid_input);
        auto sparse=c;for(auto& e:sparse.building.elevators){e.floors={false,0,0,{0,2}};e.initial_floor=0;}
        bad(invalid.load({{"N",0,0,1}},sparse),ErrorCode::infeasible);
        ScenarioSource limited(1);bad(limited.load(tied,c),ErrorCode::resource_limit);
    }
    std::cout<<assertions<<" local integration assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
