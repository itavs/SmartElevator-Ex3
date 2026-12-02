#include "smartelevator/allocation_engine.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace smartelevator;
namespace {
std::size_t assertions=0;
void check(bool b,const char* label){++assertions;if(!b)throw std::runtime_error(label);}
template<class T> void good(const T& r){check(!std::holds_alternative<Error>(r),"unexpected Error");}
template<class T> void bad(const T& r,ErrorCode code){check(std::holds_alternative<Error>(r)&&std::get<Error>(r).code==code,"wrong Error");}
CoreLimits limits(){return {16,1000,1000,100000,1000};}
SimulationConfig config(){
    ElevatorSpec a{"A",{true,-2,100,{}},0,500,5,1,1,1,1,{1,0,0}};
    auto b=a;b.id="B";
    return {"73129",{"Allocation tests",std::nullopt,a.floors,std::nullopt,{a,b}}};
}
ElevatorState state(const char* id,Floor floor,std::vector<Floor> queue={},double time=0){return {id,time,floor,std::move(queue),std::nullopt,std::nullopt};}
std::string choose(AllocationPolicy p,SimulationConfig c,ElevatorState a,ElevatorState b,OnlineRequest r){
    AllocationEngine core(p,limits());good(core.initialize(c));good(core.observe(a));good(core.observe(b));
    auto result=core.allocate(r);good(result);return std::get<Response>(result).elevator_id;
}
}
int main(){try{
    auto c=config();
    {
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());
        bad(core.allocate({"R",0,0,1}),ErrorCode::not_ready);
        auto invalid=c;invalid.building.elevators[1].id="A";bad(core.initialize(invalid),ErrorCode::invalid_input);
        invalid=c;invalid.building.elevators[0].max_speed_floors_per_s=0;bad(core.initialize(invalid),ErrorCode::invalid_input);
        good(core.initialize(c));bad(core.initialize(c),ErrorCode::conflict);
        bad(core.allocate({"pending",0.0001,0,1}),ErrorCode::not_ready);
        bad(core.allocate({"pending",0.0001,0,2}),ErrorCode::conflict);
        good(core.observe(state("A",0)));good(core.observe(state("B",0)));
        auto first=core.allocate({"pending",0.0001,0,1});good(first);check(std::get<Response>(first).elevator_id=="A","exact tie");
        auto status=std::get<PredictionStatus>(core.inspect("A"));check(status.shadow_pending&&!status.refreshed&&status.occupancy_unknown,"shadow/unknown separation");
        good(core.allocate({"pending",0.0001,0,1}));check(core.historySize()==1,"replay history unchanged");
        bad(core.allocate({"pending",0.0002,0,1}),ErrorCode::conflict);
        bad(core.allocate({"second",0.0001,0,1}),ErrorCode::not_ready);
        good(core.observe(state("A",0)));check(!std::get<PredictionStatus>(core.inspect("A")).shadow_pending,"equal-time fresh absorbs");
        bad(core.allocate({"second",0.0001,0,1}),ErrorCode::not_ready);
        good(core.observe(state("B",0)));good(core.allocate({"second",0.0001,0,1}));
        check(core.historySize()==2,"distinct attempts are not merged");
        good(core.observe(state("A",0,{1,1},5)));good(core.observe(state("B",0,{},5)));
        auto before=std::get<PredictionStatus>(core.inspect("A"));check(before.queue_entries==2&&before.anonymous_service_unknown,"repeated anonymous stops preserved");
        bad(core.observe(state("A",0,{},4)),ErrorCode::session_fault);check(core.faulted(),"regression faults session");
        check(std::get<PredictionStatus>(core.inspect("A")).capture_time_s==5,"no rollback");
        good(core.allocate({"pending",0.0001,0,1}));bad(core.allocate({"third",6,0,1}),ErrorCode::session_fault);
    }
    {
        auto q=c;q.building.elevators[0].initial_floor=4;
        auto a=state("A",4,{10}),b=state("B",0);OnlineRequest r{"R",0,5,0};
        check(choose(AllocationPolicy::estimated_destination,q,a,b,r)=="B","queue-aware 25 versus 16");
        check(choose(AllocationPolicy::nearest_source,q,a,b,r)=="A","baseline ignores queue");
        q=c;q.building.elevators[0].initial_floor=2;q.building.elevators[1].max_speed_floors_per_s=2;q.building.elevators[1].acceleration_floors_per_s2=2;
        check(choose(AllocationPolicy::estimated_destination,q,state("A",2),state("B",0),{"long",0,2,10})=="B","destination and speed");
        check(choose(AllocationPolicy::estimated_destination,q,state("A",2),state("B",0),{"short",0,2,3})=="A","short destination");
        q=c;q.building.elevators[1].max_speed_floors_per_s=1+1e-10;
        check(choose(AllocationPolicy::estimated_destination,q,state("A",0),state("B",0),{"near",0,0,100})=="B","no epsilon tie");
    }
    {
        auto a=state("A",0),b=state("B",3);a.persons=5;
        check(choose(AllocationPolicy::estimated_destination,c,a,b,{"R",0,0,1})=="B","full/no-opportunity risk preference");
        check(choose(AllocationPolicy::nearest_source,c,a,b,{"R",0,0,1})=="A","baseline no risk preference");
        a.persons.reset();a.load_kg=500;
        check(choose(AllocationPolicy::estimated_destination,c,a,b,{"R",0,0,1})=="B","one adverse dimension enough");
        b.persons=5;check(choose(AllocationPolicy::estimated_destination,c,a,b,{"R",0,0,1})=="A","all marked remains eligible");
        a=state("A",0,{1});a.persons=5;b=state("B",8);
        check(choose(AllocationPolicy::estimated_destination,c,a,b,{"R",0,2,3})=="A","possible prior service not certain unloading");
    }
    {
        auto q=c;q.building.elevators.resize(1);q.building.elevators[0].floors={false,0,0,{-2,0,2}};
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());good(core.initialize(q));good(core.observe(state("A",-2)));
        bad(core.allocate({"no",0,0,1}),ErrorCode::infeasible);
        good(core.allocate({"sparse",0,-2,2}));
        bad(core.allocate({"samefloor",0,0,0}),ErrorCode::invalid_input);
        bad(core.allocate({"nan",std::numeric_limits<double>::quiet_NaN(),0,2}),ErrorCode::invalid_input);
    }
    for(int mode=0;mode<6;++mode){
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());good(core.initialize(c));good(core.observe(state("A",0)));good(core.observe(state("B",0)));
        auto invalid=state("A",0);
        if(mode==0)invalid.load_kg=501;
        if(mode==1)invalid.queue={101};
        if(mode==2)invalid.time_s=-1;
        if(mode==3)invalid.elevator_id="unknown";
        if(mode==4)invalid.persons=6;
        if(mode==5)invalid.elevator_id="";
        bad(core.observe(invalid),ErrorCode::session_fault);check(core.faulted(),"bad observation faults");
    }
    {
        auto budget=limits();budget.history_entries=1;AllocationEngine core(AllocationPolicy::estimated_destination,budget);
        good(core.initialize(c));good(core.observe(state("A",0)));good(core.observe(state("B",0)));good(core.allocate({"one",0,0,1}));
        good(core.observe(state("A",0)));good(core.observe(state("B",0)));
        bad(core.allocate({"two",0,0,1}),ErrorCode::resource_limit);check(!std::get<PredictionStatus>(core.inspect("A")).shadow_pending,"resource failure no shadow");good(core.allocate({"one",0,0,1}));
    }
    {
        auto budget=limits();budget.text_bytes=c.seed.size()+c.building.name.size()+2;
        for(const auto& e:c.building.elevators)budget.text_bytes+=2*e.id.size();
        AllocationEngine core(AllocationPolicy::estimated_destination,budget);
        good(core.initialize(c));good(core.observe(state("A",0)));good(core.observe(state("B",0)));
        bad(core.allocate({"R",0,0,1}),ErrorCode::resource_limit);
        check(!std::get<PredictionStatus>(core.inspect("A")).shadow_pending&&core.historySize()==1,"final text failure retains pending only");
    }
    {
        auto q=c;q.building.elevators.resize(1);q.building.elevators[0].floors={false,0,0,{2,0,-2}};
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());good(core.initialize(q));
        good(core.observe(state("A",-2)));good(core.allocate({"unsorted",0,-2,2}));
    }
    {
        auto q=c;q.building.elevators[0].max_speed_floors_per_s=std::numeric_limits<double>::denorm_min();
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());good(core.initialize(q));good(core.observe(state("A",0)));good(core.observe(state("B",0)));
        bad(core.allocate({"overflow",0,0,2}),ErrorCode::numeric);check(!std::get<PredictionStatus>(core.inspect("A")).shadow_pending&&!std::get<PredictionStatus>(core.inspect("B")).shadow_pending,"numeric failure no orphan/no fallback");
    }
    {
        auto budget=limits();budget.elevators=1;AllocationEngine small(AllocationPolicy::estimated_destination,budget);
        bad(small.initialize(c),ErrorCode::resource_limit);check(!small.ready(),"rejected fleet not ready");
        budget=limits();budget.queue_entries=1;AllocationEngine core(AllocationPolicy::estimated_destination,budget);
        good(core.initialize(c));good(core.observe(state("A",0,{1})));good(core.observe(state("B",0)));
        bad(core.observe(state("A",0,{1,2})),ErrorCode::resource_limit);
        check(core.faulted()&&std::get<PredictionStatus>(core.inspect("A")).queue_entries==1,"queue resource failure retains prior raw state");
    }
    {
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());good(core.initialize(c));
        good(core.observe(state("A",0)));good(core.observe(state("B",10)));
        good(core.allocate({"first",0,0,1}));good(core.observe(state("A",0,{0,1})));good(core.observe(state("B",10)));
        good(core.allocate({"new-attempt",0,0,1}));good(core.observe(state("A",0,{0,1})));good(core.observe(state("B",10)));
        check(core.historySize()==2&&!std::get<PredictionStatus>(core.inspect("A")).shadow_pending,"shared identical fresh queue absorbs shadow without erasing attempt history");
        good(core.observe(state("A",1)));good(core.observe(state("B",10)));
        check(core.historySize()==2,"disappeared queue is no lifecycle outcome");good(core.allocate({"first",0,0,1}));
    }
    {
        auto q=c;const auto low=std::numeric_limits<Floor>::min(),high=std::numeric_limits<Floor>::max();
        q.building.floors={false,0,0,{low,0,high}};
        for(auto& e:q.building.elevators){e.floors=q.building.floors;e.initial_floor=0;}
        check(choose(AllocationPolicy::nearest_source,q,state("A",low),state("B",high),{"wide",0,0,high})=="B","baseline exact unsigned extreme-floor distance");
        AllocationEngine core(AllocationPolicy::estimated_destination,limits());good(core.initialize(q));good(core.observe(state("A",low)));good(core.observe(state("B",high)));
        bad(core.allocate({"wide",0,0,high}),ErrorCode::unsupported_domain);
    }
    std::cout<<assertions<<" allocation assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
