#include "simulation_test_support.hpp"
#include "simulation_trace.hpp"
#include "smartelevator/presentation_mailbox.hpp"
#include <algorithm>
using namespace smartelevator;using namespace simulation_test;
int main(){try{
    auto c=config();c.building.elevators.resize(1);auto prepared=RunSession::prepare(c,{{"R",0,0,2},{"S",0,0,1}},{70},AllocationPolicy::estimated_destination);good(prepared);auto session=std::move(std::get<std::unique_ptr<RunSession>>(prepared));
    auto first=session->snapshot();good(first);auto owned=std::get<GuiSnapshot>(first);check(owned.evaluation.originals==2&&owned.released_originals==0,"Original cohort separate from released count");
    std::uint64_t sequence=0;bool saw_motion=false,saw_reservation=false;
    while(!session->terminal()){
        good(session->singleStep());auto current=session->snapshot();good(current);const auto& s=std::get<GuiSnapshot>(current);
        check(s.sequence>sequence&&s.recent_events.size()<=64&&s.floor_labels.size()<=32,"Bounded coherent snapshot generation");sequence=s.sequence;
        check(s.elevators[0].stop_preview.size()<=16,"Bounded queue display");
        const auto& car=s.elevators[0];saw_reservation|=car.physical.entry_reserved;
        if(car.motion){saw_motion=true;close(presentationPosition(car,s.virtual_time_s),car.physical.position);check(presentationPosition(car,car.motion->start_s-1)==car.motion->from&&presentationPosition(car,car.motion->start_s+car.motion->duration_s+1)==car.motion->to,"Presentation interpolation stays on committed leg");}
    }
    check(saw_motion&&saw_reservation,"Actual engine phases exposed");check(owned.sequence==0&&owned.released_originals==0&&owned.elevators[0].remaining_stops==0,"Old snapshots own independent immutable data");
    auto terminal=session->snapshot();good(terminal);check(std::get<GuiSnapshot>(terminal).evaluation.total_s==session->finalResult()->evaluation.total_s,"Snapshot uses authoritative evaluator");
    PresentationMailbox mailbox;mailbox.reset(1);auto immutable=std::make_shared<const GuiSnapshot>(std::get<GuiSnapshot>(terminal));
    for(std::uint64_t n=1;n<=1000;++n)check(mailbox.publish({1,n,0,0,immutable}),"Latest frame accepted");
    check(!mailbox.publish({1,999,0,0,immutable}),"Older frame rejected");auto frames=mailbox.take();check(frames[0]&&frames[0]->serial==1000&&!frames[1],"One bounded latest slot, not a frame queue");
    check(!mailbox.take()[0],"Mailbox move drains frame");mailbox.reset(2);check(!mailbox.publish({1,1001,0,0,immutable}),"Reset rejects late callbacks from old generation");
    good(session->takeResult());bad(session->snapshot());
    std::vector<Request> batch;
    for(char id='A';id<='L';++id)batch.push_back({std::string(1,id),0,0,2});
    auto queued=RunSession::prepare(c,batch,{70},AllocationPolicy::estimated_destination);
    good(queued);
    auto& run=*std::get<std::unique_ptr<RunSession>>(queued);
    check(!std::get<GuiSnapshot>(run.snapshot()).last_assignment,"No decision before receipt");
    run.resume();
    while(!run.terminal())good(run.advance());
    auto summary=std::get<GuiSnapshot>(run.snapshot());
    check(summary.journal_size==run.finalResult()->journal.records().size(),"Journal watermark matches evidence");
    check(std::none_of(summary.recent_events.begin(),summary.recent_events.end(),[](const auto& event){
        return event.kind==EventKind::response_received;
    }),"Latest allocation aged out of the activity window");
    check(summary.last_assignment && summary.last_assignment->request_id=="L" &&
          summary.last_assignment->elevator_id=="A" && summary.last_assignment->pickup==0 &&
          summary.last_assignment->destination==2,"Dashboard retains the actual assignment and route");
    auto large=c;large.building.floors={true,-1000000,1000000,{}};large.building.elevators[0].floors=large.building.floors;
    auto huge=RunSession::prepare(large,{}, {70},AllocationPolicy::estimated_destination);good(huge);auto view=std::get<std::unique_ptr<RunSession>>(huge)->snapshot();good(view);check(std::get<GuiSnapshot>(view).floor_labels.size()==32,"Huge building has bounded floor-label projection");
    std::cout<<assertions<<" snapshot/ownership/mailbox assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
