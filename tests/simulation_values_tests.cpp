#include "simulation_test_support.hpp"
#include <limits>
using namespace smartelevator;using namespace simulation_test;
int main(){try{
    good(validateRunSettings({70}));bad(validateRunSettings({0}));bad(validateRunSettings({std::numeric_limits<double>::infinity()}));
    close(std::get<double>(addTime(1,0,10)),1);close(std::get<double>(addTime(1,2,10)),3);
    bad(addTime(10,1,10));bad(addTime(1e9,1e-12,1e9));bad(addTime(0,-1,10));
    auto z=serviceLatent("73129","G1");good(z);check(std::get<double>(z)==std::get<double>(serviceLatent("73129","G1")),"Stable private latent");
    close(std::get<double>(z),0.27052313504345959); // Independent Python byte/PRNG/Box-Muller reference.
    check(std::get<double>(z)!=std::get<double>(serviceLatent("73129","G2")),"Original identity association");
    check(std::get<double>(z)!=std::get<double>(serviceLatent("73130","G1")),"Seed association");
    close(std::get<double>(serviceDuration(-5,{1,1,0.2})),0.2);close(std::get<double>(serviceDuration(5,{1,0,0})),1);
    bad(serviceDuration(std::numeric_limits<double>::quiet_NaN(),{1,0,0}));
    auto c=config();TripRegistry registry;good(registry.initialize({{"R",1000,0,1}},c,{70}));
    good(registry.addAttempt({"R",1,0,1},0,10));good(registry.release("R"));good(registry.assign({"R","A"}));
    good(registry.assign({"R","A"}));bad(registry.assign({"R","B"}));
    EventJournal journal(20);
    // Evidence-unit fixture, not a claim of a physical run.
    RecordedEvent e{EventKind::pickup,2,2,1,0,"R","A",0};good(journal.record(e));good(registry.apply(e));bad(journal.record(e));bad(registry.apply(e));
    e={EventKind::boarding_complete,3,3,2,0,"R","A",0};good(journal.record(e));good(registry.apply(e));
    e={EventKind::destination_complete,5,6,3,0,"R","A",1};good(journal.record(e));good(registry.apply(e));
    auto before=Evaluator::evaluate(registry,journal,5);good(before);check(!std::get<Evaluation>(before).total_s,"Occurrence before receipt must stay hidden");
    auto done=Evaluator::evaluate(registry,journal,6);good(done);close(*std::get<Evaluation>(done).total_s,4);
    check(!registry.trips()[0].exit_s,"Destination completion is not exit");
    e={EventKind::physical_exit,7,7,4,0,"R","A",1};good(journal.record(e));good(registry.apply(e));close(*registry.trips()[0].exit_s,7);
    check(!std::get<Evaluation>(Evaluator::evaluate(registry,journal,7,false)).total_s,"Incomplete audit cannot certify objective");
    EventJournal limited(1);good(limited.record({EventKind::request_created,0,0,0,0,"R","",0}));bad(limited.record({EventKind::request_released,0,0,0,0,"R","",0}));
    EventJournal receipt(10);good(receipt.record({EventKind::request_created,0,0,0,0,"R","",0}));
    good(receipt.record({EventKind::response_received,5,5,0,0,"R","A",0}));
    check(std::get<std::vector<RecordedEvent>>(receipt.observedThrough(4)).size()==1,"Original ASSIGN time cannot backdate receipt evidence");
    check(std::get<std::vector<RecordedEvent>>(receipt.observedThrough(5)).size()==2,"Receipt appears at actual observation cutoff");
    bad(receipt.record({EventKind::destination_complete,5,5,0,0,"R","A",1}));
    bad(receipt.observedThrough(-1));
    bad(receipt.record({EventKind::request_released,4,4,0,0,"R","",0}));
    bad(receipt.record({EventKind::pickup,6,6,2,0,"R","A",0}));
    std::cout<<assertions<<" simulation value/evidence assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
