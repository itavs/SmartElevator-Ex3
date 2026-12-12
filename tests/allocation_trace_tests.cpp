#include "smartelevator/transport.hpp"
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace smartelevator;
using namespace smartelevator::transport;
namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
template<class T> T take(std::variant<T,Error> value) {
    if (auto* error=std::get_if<Error>(&value)) throw std::runtime_error(error->message);
    return std::get<T>(std::move(value));
}
struct Leg {
    char car;
    std::string_view phase;
    Floor from,to;
    double travel,open,service,close,subtotal;
};
struct Sample : SessionTrace {
    std::array<Leg,16> legs{};
    struct Candidate {char car; bool full,risk,leading; double score; std::string_view reason;};
    std::array<Candidate,8> choices{};
    std::size_t observations=0,leg_count=0,candidates=0,replays=0,excluded_count=0,accepted=0;
    std::size_t begins=0,ends=0,rejections=0,started=0,finishes=0;
    std::size_t queue_size=0;
    Floor first_stop=0;
    bool normal=false,identified=false,accepted_start=true;
    std::int64_t clock=0;
    std::optional<std::int64_t> elapsed;
    bool start(std::string_view) noexcept override {++started;return accepted_start;}
    void finish(bool closed) noexcept override {normal=closed;++finishes;}
    void begin(const OnlineRequest* r) noexcept override {++begins;identified=r!=nullptr;}
    void rejected(const Error&) noexcept override {++rejections;}
    void end(std::optional<std::int64_t> duration) noexcept override {elapsed=duration;++ends;}
    std::int64_t micros() noexcept override {clock+=13;return clock;}
    void observation(const ElevatorState& s,const OnlineRequest*) noexcept override {
        ++observations;
        if(s.elevator_id=="A"){queue_size=s.queue.size();if(queue_size)first_stop=s.queue.front();}
    }
    void leg(const std::string& id,const char* phase,Floor from,Floor to,double travel,
             double open,double service,double close,double subtotal) noexcept override {
        legs[leg_count++%legs.size()]={id.front(),phase,from,to,travel,open,service,close,subtotal};
    }
    void candidate(const std::string& id,bool full,bool risk,double score,bool leading,const char* why) noexcept override {
        choices[candidates++%choices.size()]={id.front(),full,risk,leading,score,why};
    }
    void excluded(const std::string&,const char*) noexcept override {++excluded_count;}
    void decision(const Response&,bool retained,const char*) noexcept override {++accepted;if(retained)++replays;}
};
SimulationConfig config(){
    ElevatorSpec a{"A",{true,0,10,{}},4,500,5,1,1,1,1,{1,0,0}};
    auto b=a;b.id="B";b.initial_floor=0;
    return {"1",{"Trace fixture",{},a.floors,{},{a,b}}};
}
ElevatorState state(std::string car, Floor floor, std::vector<Floor> queue={}) {
    return {std::move(car),0,floor,std::move(queue),{},{}};
}
void exactPath(){
    Sample s;
    AllocationEngine engine(AllocationPolicy::estimated_destination,core_limits,&s);
    take(engine.initialize(config()));
    take(engine.observe(state("A",4,{10}))); take(engine.observe(state("B",0)));
    OnlineRequest r{"R",0,5,0};
    check(take(engine.allocate(r)).elevator_id=="B","Expected queue-aware winner");
    check(s.observations==2 && s.queue_size==1 && s.first_stop==10,"Raw observation");
    check(s.leg_count==5 && s.legs[0].phase=="queue" && s.legs[0].car=='A' &&
          s.legs[0].from==4 && s.legs[0].to==10 && s.legs[0].travel==7 && s.legs[0].open==1 &&
          s.legs[0].service==0 && s.legs[0].close==1 && s.legs[0].subtotal==9,"Anonymous visit");
    check(s.legs[1].phase=="pickup" && s.legs[1].travel==6 && s.legs[1].service==1 &&
          s.legs[1].subtotal==18 && s.legs[2].phase=="destination" &&
          s.legs[2].close==0 && s.legs[2].subtotal==25,"Service and cumulative score");
    check(s.candidates==2 && s.choices[0].score==25 && s.choices[1].score==16 &&
          s.choices[1].reason=="lower_etd" && s.choices[1].leading,"Exact candidate scores");
    check(take(engine.allocate(r)).elevator_id=="B" && s.replays==1 && s.leg_count==5,"Replay without rescoring");
    take(engine.observe(state("A",0)));take(engine.observe(state("B",0)));
    check(take(engine.allocate({"T",0,5,0})).elevator_id=="A" &&
          s.choices[3].reason=="id_tie" && !s.choices[3].leading,"Byte-order tie");
    auto full=state("A",0);full.persons=5;
    take(engine.observe(full));take(engine.observe(state("B",0)));
    check(take(engine.allocate({"F",0,5,0})).elevator_id=="B" && s.choices[4].risk &&
          s.choices[5].reason=="preferred_capacity_pool","Capacity preference");
    auto limited=config();limited.building.elevators[0].floors={true,0,4,{}};
    AllocationEngine restricted(AllocationPolicy::estimated_destination,core_limits,&s);
    take(restricted.initialize(limited));take(restricted.observe(state("A",4)));take(restricted.observe(state("B",0)));
    check(take(restricted.allocate(r)).elevator_id=="B" && s.excluded_count==1,"Eligibility exclusion");
}
void sessionCases(){
    const std::string token="TE1_0123456789abcdef0123456789abcdef";
    for(auto session:{std::string("LiveSimulator1"),token}){
        Sample s;
        {
            AllocatorSession server(&s);
            take(server.handle({1,"HELLO",session,1,0,"{}"}));
            auto result=server.handle({1,"REQUEST",session,2,0,"{}"});
            check(std::holds_alternative<Error>(result),"Unexpected request must fail");
        }
        const unsigned expected=session==token;
        check(s.started==expected && s.begins==expected && s.ends==expected &&
              s.finishes==expected && s.rejections==expected && !s.elapsed && !s.identified,
              "Partial invalid request and legacy session behavior");
    }
    check(!traceSession(token+"a") && !traceSession("TE1_0123456789abcdef0123456789abcdeZ"),"Strict opt-in");
    Sample s;
    {
        AllocatorSession server(&s);
        std::uint64_t n=1;
        auto send=[&](std::string type,std::string data="{}"){
            return server.handle({1,std::move(type),token,n++,0,std::move(data)});
        };
        take(send("HELLO"));
        take(send("CONFIG",R"({"seed":1,"building":{"name":"Test","floors":{"min":0,"max":5},"elevators":[{"id":"A","floors":{"min":0,"max":5},"initial_floor":0,"max_weight_kg":500,"max_persons":5,"door_open_s":1,"door_close_s":1,"max_speed_floors_per_s":1,"acceleration_floors_per_s2":1,"boarding_time_s":{"mean":1,"std":0,"min":0}}]}})"));
        take(send("OBS_BEGIN"));take(send("OBS",take(stateJson(state("A",0)))));take(send("OBS_END"));
        auto payload=take(requestJson({"R",0,0,5}));
        check(take(send("REQUEST",payload))->type=="RESPONSE" && s.elapsed==13,"Monotonic core bracket");
        check(take(send("REQUEST",payload))->type=="RESPONSE" && s.replays==1 && s.elapsed==13,"Timed replay");
        check(std::holds_alternative<Error>(send("REQUEST",take(requestJson({"R",0,0,4})))) &&
              s.rejections==1 && s.elapsed==13 && s.ends==3 && s.identified,"Timed core rejection");
    }
    check(!s.normal && s.finishes==1,"Failed session footer");
}
void hostTiming(){
    using clock=std::chrono::steady_clock;
    std::array<std::int64_t,2> nanos{};
    constexpr unsigned repetitions=3000;
    Sample sample;
    const auto c=config();const auto a=state("A",4,{10}),b=state("B",0);const OnlineRequest r{"R",0,5,0};
    for(unsigned i=0;i<repetitions;++i)for(unsigned pass=0;pass!=2;++pass){
        const unsigned on=(i+pass)%2;
        AllocationEngine e(AllocationPolicy::estimated_destination,core_limits,on?&sample:nullptr);
        take(e.initialize(c));take(e.observe(a));take(e.observe(b));
        const auto start=clock::now();
        auto choice=e.allocate(r);
        nanos[on]+=std::chrono::duration_cast<std::chrono::nanoseconds>(clock::now()-start).count();
        check(take(std::move(choice)).elevator_id=="B","On/off paired choice");
    }
    check(sample.leg_count==repetitions*5 && sample.accepted==repetitions,"Observer active for every measured request");
    std::cout<<"Host-only core mean ns per allocation, "<<repetitions<<" pairs: disabled="
             <<nanos[0]/repetitions<<", bounded test observer="<<nanos[1]/repetitions
             <<" (excludes firmware queue, sender, transport and ESP CPU).\n";
}
}
int main(){
    try {exactPath();sessionCases();hostTiming();std::cout<<"Allocation trace checks passed\n";}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
