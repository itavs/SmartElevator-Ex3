#include "smartelevator/output_csv.hpp"
#include "simulation_test_support.hpp"
#include <fstream>
#include <functional>
#include <locale>
#include <set>
#include <sstream>
using namespace smartelevator;
using namespace simulation_test;
namespace {
const std::string header="request_id,time_s,src,dst,elevator_id,event,floor\n";
RunResult run(const SimulationConfig& c,const std::vector<Request>& requests,RunSettings settings={70},AllocationPolicy policy=AllocationPolicy::estimated_destination) {
    auto result=RunCoordinator::run(c,requests,settings,policy);good(result);return std::get<RunResult>(std::move(result));
}
std::string csv(const RunResult& r){auto result=outputCsv(r);good(result);return std::get<std::string>(result);}
void rejects(const RunResult& r,const std::string& reason="") {
    const auto result=outputCsv(r);bad(result);
    if(!reason.empty())check(std::get<Error>(result).message.find(reason)!=std::string::npos,"Specific export diagnostic");
}
RunResult changed(const RunResult& source,const std::function<void(std::vector<RecordedEvent>&)>& edit) {
    RunResult result=source;auto records=source.journal.records();edit(records);
    result.journal=EventJournal(records.size()+1);
    std::uint64_t id=0;for(auto& e:records){if(e.physical_id)e.physical_id=++id;good(result.journal.record(e));}
    return result;
}
// Independent CSV reader including quoted commas, doubled quotes and embedded CR/LF.
std::vector<std::vector<std::string>> parse(const std::string& s) {
    std::vector<std::vector<std::string>> rows;std::vector<std::string> row;std::string field;bool quote=false;
    for(std::size_t i=0;i<s.size();++i) {
        char c=s[i];
        if(c=='"'){if(quote&&i+1<s.size()&&s[i+1]=='"'){field+='"';++i;}else quote=!quote;}
        else if(!quote&&(c==','||c=='\n')){row.push_back(field);field.clear();if(c=='\n'){rows.push_back(row);row.clear();}}
        else field+=c;
    }
    check(!quote&&field.empty()&&row.empty(),"Well formed complete CSV");return rows;
}
std::string read(const std::filesystem::path& path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
struct FailBuffer:std::streambuf {std::streamsize xsputn(const char*,std::streamsize) override{return 0;} int overflow(int) override{return traits_type::eof();}};
struct FlushFailBuffer:std::stringbuf {int sync() override{return -1;}};
struct CommaDecimal:std::numpunct<char>{char do_decimal_point() const override{return ',';}};
}
int main(int argc,char** argv){try{
    check(argc==2,"Build-directory argument");
    auto c=config();c.building.elevators.resize(1);
    const auto single=run(c,{{"R",0,0,2}});
    const auto exact=header+"\"R\",0,0,2,\"A\",ASSIGN,0\n\"R\",1,0,2,\"A\",PICKUP,0\n\"R\",7,0,2,\"A\",DROPOFF,2\n";
    check(csv(single)==exact,"Exact schema/assignment/source-door/destination-door times, not physical exit");
    check(csv(run(c,{}))==header,"Empty complete cohort has header only");
    const auto many=run(c,{{"A",0,0,2},{"B",500,0,1}});
    auto rows=parse(csv(many));check(rows.size()==7,"Three rows per attempt plus header");
    check(rows[1][0]=="A"&&rows[2][0]=="B"&&rows[2][1]=="0.5","Sort by output time rather than journal receipt order");
    for(std::size_t i=1;i<rows.size();++i)check(rows[i].size()==7&&rows[i][4]=="A","Exact columns and elevator");
    auto fleet=config();fleet.building.elevators[1].initial_floor=5;
    const auto multiple=run(fleet,{{"Y",0,5,6},{"Z",0,0,2}});
    auto fleet_rows=parse(csv(multiple));std::set<std::string> cars;
    for(std::size_t i=1;i<fleet_rows.size();++i)cars.insert(fleet_rows[i][4]);
    check(cars.size()==2&&fleet_rows.size()==7,"Multiple elevator identity preserved");
    check(fleet_rows[1][0]=="Y"&&fleet_rows[2][0]=="Z","Stable byte-ID ordering at equal time");
    check(csv(multiple)==csv(run(fleet,{{"Y",0,5,6},{"Z",0,0,2}})),"Identical input reproducibility");
    auto zero=c;auto& car=zero.building.elevators[0];car.door_open_s=car.door_close_s=0;car.boarding_time_s={0.1,0,0};
    auto tied=parse(csv(run(zero,{{"R",0,0,1}})));
    check(tied[1][5]=="ASSIGN"&&tied[2][5]=="PICKUP"&&tied[1][1]==tied[2][1],"Equal-time event rank deterministic");
    auto text=c;text.building.elevators[0].id=u8"Car,\"\r\n\u00e9";
    const std::string id=u8"Passenger,\"\r\n\u00e9";auto escaped=parse(csv(run(text,{{id,0,0,2}})));
    check(escaped.size()==4&&escaped[1][0]==id&&escaped[3][4]==text.building.elevators[0].id,"UTF-8 CSV escaping round trip");
    auto old=std::locale();std::locale::global(std::locale(old,new CommaDecimal));
    auto localized=csv(many);std::locale::global(old);check(localized==csv(many),"Locale-independent decimal point");
    // Existing actual retry fixture: no synthetic successful rows for failed attempts.
    auto retry=config();retry.building.elevators[0].max_weight_kg=50;retry.building.elevators[1].max_persons=1;
    auto failed=run(retry,{{"R",0,0,1},{"S",0,5,0},{"T",2500,2,3}},{70},AllocationPolicy::nearest_source);
    check(failed.registry.attempts().size()>failed.registry.trips().size(),"Actual retry history present");rejects(failed,"failed pickup");
    auto light=c;light.building.elevators[0].max_weight_kg=50;rejects(run(light,{{"R",0,0,2}}),"infeasible");
    rejects(run(c,{{"R",0,0,2}},RunSettings{70,1000,100,100,1e9,0}),"not physically completed");
    rejects(run(c,{{"R",0,0,2}},RunSettings{70,1000,100,100,1e9,7.5}),"not physically completed");
    for(bool after_pickup:{false,true}) {
        auto prepared=RunSession::prepare(c,{{"R",0,0,2}},{70},AllocationPolicy::estimated_destination);good(prepared);
        auto session=std::move(std::get<std::unique_ptr<RunSession>>(prepared));
        if(after_pickup)while(session->now()<2){good(session->singleStep());}
        good(session->cancel());auto result=session->takeResult();good(result);
        const auto& cancelled=std::get<RunResult>(result);bool observed_pickup=false;
        for(const auto& e:cancelled.journal.records())observed_pickup|=e.kind==EventKind::pickup;
        check(observed_pickup==after_pickup,"Cancellation fixture covers before versus after actual pickup");
        rejects(std::get<RunResult>(result),"not physically completed");
    }
    rejects(changed(single,[](auto& events){for(auto& e:events)if(e.kind==EventKind::pickup){e.floor=1;break;}}),"stop");
    rejects(changed(single,[](auto& events){events.erase(std::find_if(events.begin(),events.end(),[](const auto& e){return e.kind==EventKind::actual_stop;}));}),"stop");
    rejects(changed(single,[](auto& events){auto it=std::find_if(events.begin(),events.end(),[](const auto& e){return e.kind==EventKind::pickup;});events.insert(it,*it);}),"chronology");
    rejects(changed(single,[](auto& events){for(auto& e:events)if(e.kind==EventKind::response_received){e.elevator_id="Other";break;}}),"elevator");
    rejects(changed(single,[](auto& events){for(auto& e:events)if(e.kind==EventKind::doors_open){e.floor=1;break;}}),"stop");
    rejects(changed(single,[](auto& events){events.erase(std::find_if(events.begin(),events.end(),[](const auto& e){return e.kind==EventKind::request_created;}));}),"orchestration");
    auto inconsistent=single;inconsistent.evaluation.total_s=0;rejects(inconsistent,"evaluation");
    auto missing=single;missing.journal=EventJournal(1);rejects(missing,"three rows");
    auto pending=single;pending.pending_response=Response{"R","A"};rejects(pending,"unresolved");
    // A new, uncovered visit after a complete lifecycle must not be silently omitted.
    rejects(changed(single,[](auto& events){auto stop=*std::find_if(events.begin(),events.end(),[](const auto& e){return e.kind==EventKind::actual_stop;});stop.occurred_s=stop.observed_s=9;events.push_back(stop);}),"stop");
    auto path=std::filesystem::path(argv[1])/"output-csv-tests";
    check(!std::filesystem::exists(path),"Test directory must be fresh (removed after success)");std::filesystem::create_directory(path);
    auto output=path/"output.csv";good(publishOutputCsv(output,single));check(read(output)==exact,"Complete published bytes");
    bad(publishOutputCsv(output,many));check(read(output)==exact,"Existing file never overwritten");
    bad(publishOutputCsv(path/"absent"/"output.csv",single));
    bad(publishOutputCsv(path,single));check(std::filesystem::is_directory(path),"Directory target preserved");
    bad(publishOutputCsv(path/"rejected.csv",failed));check(!std::filesystem::exists(path/"rejected.csv"),"No misleading file on eligibility failure");
    std::size_t entries=0;for(const auto& entry:std::filesystem::directory_iterator(path)){(void)entry;++entries;}
    check(entries==1,"Temporary staging cleaned on successful and failed publication");
    FailBuffer buffer;std::ostream broken(&buffer);bad(writeOutputCsv(broken,single));
    broken.clear();broken.exceptions(std::ios::badbit|std::ios::failbit);bad(writeOutputCsv(broken,single));
    FlushFailBuffer flush_buffer;std::ostream flush_failed(&flush_buffer);bad(writeOutputCsv(flush_failed,single));
    std::ostringstream clean;bad(writeOutputCsv(clean,failed));check(clean.str().empty(),"Eligibility failure writes no stream prefix");
    std::filesystem::remove(output);std::filesystem::remove(path);
    std::cout<<assertions<<" output CSV assertions passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
