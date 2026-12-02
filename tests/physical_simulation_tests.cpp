#include "simulation_test_support.hpp"
#include "smartelevator/simulation_engine.hpp"
using namespace smartelevator;using namespace simulation_test;
namespace {
void append(SimulationEngine& engine,const char* id,std::size_t trip,OnlineRequest r,double weight=70,double service=1){
    auto plan=engine.plan(id);good(plan);auto proposed=ServiceScheduler::append(std::get<StopPlan>(plan),trip,r,weight,service);good(proposed);good(engine.accept(std::get<StopPlan>(proposed)));
}
RecordedEvent step(SimulationEngine& e){auto event=e.step();good(event);return std::get<RecordedEvent>(event);}
}
int main(){try{
    auto c=config();c.building.elevators.resize(1);c.building.elevators[0].max_persons=1;
    {
        SimulationEngine e;good(e.initialize(c,{70}));auto initial=std::get<PhysicalView>(e.physical("A"));close(initial.position,0);check(initial.phase==PhysicalPhase::idle&&initial.onboard==0&&initial.load_kg==0,"Initial empty stationary cabin");
        append(e,"A",0,{"R",0,0,2});check(std::get<ElevatorState>(e.observe("A")).queue==std::vector<Floor>({0,2}),"Complete accepted queue");
        close(e.now(),0);check(step(e).kind==EventKind::actual_stop,"Zero-distance source is actual stop");
        check(step(e).kind==EventKind::doors_open,"Door opening");close(e.now(),1);
        check(step(e).kind==EventKind::pickup,"Pickup at source door opening");check(!e.canBoard("A",70),"Entry reservation prevents overbooking");
        check(std::get<PhysicalView>(e.physical("A")).entry_reserved,"Reservation remains explicit");
        check(step(e).kind==EventKind::boarding_complete,"Physical boarding follows pickup");close(e.now(),2);
        check(step(e).kind==EventKind::doors_closed,"Door close completion");check(step(e).kind==EventKind::motion_started,"Actual leg starts");
        good(e.advanceTo(4.5));close(std::get<PhysicalView>(e.physical("A")).position,1);check(std::get<ElevatorState>(e.observe("A")).floor==1,"Last passed non-service stop is not service event");
        bad(e.advanceTo(7));bad(e.advanceTo(4));
        auto old=std::get<StopPlan>(e.plan("A"));auto rejected=old;rejected.work.clear();bad(e.accept(rejected));
        check(std::get<StopPlan>(e.plan("A")).work.size()==old.work.size(),"Rejected plan atomicity");
        append(e,"A",1,{"S",4,0,1});close(std::get<PhysicalView>(e.physical("A")).position,1);
        check(std::get<ElevatorState>(e.observe("A")).queue==std::vector<Floor>({2,0,1}),"Append preserves active movement and repetitions");bad(e.accept(old));
        auto arrival=step(e);check(arrival.kind==EventKind::actual_stop,"Destination arrival");close(e.now(),6);close(std::get<PhysicalView>(e.physical("A")).position,2);
        step(e);auto destination=step(e);check(destination.kind==EventKind::destination_complete,"Measured destination event");close(e.now(),7);
        check(std::get<PhysicalView>(e.physical("A")).onboard==1&&!e.canBoard("A",70),"Completion does not release capacity");
        check(step(e).kind==EventKind::physical_exit,"Physical exit");close(e.now(),8);check(e.canBoard("A",70)&&e.capacityEpoch("A")==1,"Exit releases capacity");
    }
    {
        auto q=c;q.building.floors={false,0,0,{-2,0,2}};q.building.elevators[0].floors=q.building.floors;q.building.elevators[0].initial_floor=-2;
        q.building.elevators[0].max_speed_floors_per_s=2;q.building.elevators[0].acceleration_floors_per_s2=2;
        q.building.elevators[0].door_open_s=0;q.building.elevators[0].door_close_s=0;
        SimulationEngine e;good(e.initialize(q,{70}));append(e,"A",0,{"T",0,0,2},70,0);
        check(step(e).kind==EventKind::motion_started,"Triangular start from negative floor");good(e.advanceTo(0.5));close(std::get<PhysicalView>(e.physical("A")).position,-1.75);
        check(std::get<ElevatorState>(e.observe("A")).floor==-2,"Sparse building reports last existing floor");
        std::size_t transitions=1,stops=0;while(e.nextEventTime()){auto event=step(e);if(event.kind==EventKind::actual_stop)++stops;check(++transitions<30,"Zero-duration transitions progress");}
        check(stops==2,"Passing floors produce no actual service stops");close(e.now(),4);
    }
    {
        // Direct engine stress plan: general valid precedence, NOT the production append-pair scheduler.
        // Actual events exercise overlapping occupancy and failed pickup without fabricated outcomes.
        SimulationEngine e;good(e.initialize(c,{70}));OnlineRequest r{"R",0,0,2},s{"S",0,0,1};
        StopPlan plan{"A",0,{{0,r,true,70,1},{1,s,true,70,1},{0,r,false,70,1},{1,s,false,70,1}}};good(e.accept(plan));
        bool failed=false,exited=false;std::size_t steps=0;
        while(e.nextEventTime()){
            auto fact=step(e);check(++steps<50,"Bounded capacity stress plan");
            if(fact.kind==EventKind::pickup_failed){failed=true;check(fact.attempt_id=="S","Only full pickup fails");auto queue=std::get<ElevatorState>(e.observe("A")).queue;check(queue==std::vector<Floor>({0,2}),"Remove only failed attempt destination");}
            if(fact.kind==EventKind::physical_exit)exited=true;
            auto view=std::get<PhysicalView>(e.physical("A"));check(view.onboard<=1&&view.load_kg<=500,"Capacity never overbooked");
        }
        check(failed&&exited,"Full car later physically exits");
    }
    {
        SimulationEngine e;auto small=c;small.building.elevators[0].max_weight_kg=50;good(e.initialize(small,{70}));append(e,"A",0,{"heavy",0,0,1});
        bool failed=false;while(e.nextEventTime())if(step(e).kind==EventKind::pickup_failed)failed=true;check(failed,"Weight enforced independently of person count");
        auto unsupported=c;unsupported.building.elevators[0].max_speed_floors_per_s=1e-12;SimulationEngine other;bad(other.initialize(unsupported,{70}));
    }
    {
        auto q=c;q.building.elevators[0].initial_floor=10;q.building.elevators[0].max_speed_floors_per_s=2;
        SimulationEngine e;good(e.initialize(q,{70}));append(e,"A",0,{"descending",0,-2,0});step(e);
        good(e.advanceTo(0.5));close(std::get<PhysicalView>(e.physical("A")).position,9.875);check(std::get<ElevatorState>(e.observe("A")).floor==10,"Descending last-passed floor uses ceiling");
        good(e.advanceTo(3));close(std::get<PhysicalView>(e.physical("A")).position,6);check(std::get<ElevatorState>(e.observe("A")).floor==6,"Descending cruise floor");
        auto arrival=step(e);check(arrival.kind==EventKind::actual_stop&&arrival.floor==-2,"Negative destination reached at rest");close(e.now(),8);
    }
    {
        auto q=config();for(auto& car:q.building.elevators){car.initial_floor=0;car.door_open_s=0;car.door_close_s=0;}
        SimulationEngine e;good(e.initialize(q,{70}));append(e,"B",0,{"B-trip",0,0,1});
        for(std::size_t n=0;;++n){check(n<30,"Reach destination service");if(step(e).kind==EventKind::destination_complete)break;}
        close(e.now(),3);append(e,"A",1,{"A-trip",3,0,1});
        for(std::size_t n=0;n<3;++n)step(e);
        auto first=step(e);check(first.kind==EventKind::physical_exit&&first.elevator_id=="B","Equal-time completed exit precedes independent boarding completion despite ID order");
        auto second=step(e);check(second.kind==EventKind::boarding_complete&&second.elevator_id=="A","Independent equal-time event remains causal");
    }
    std::cout<<assertions<<" physical simulation assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
