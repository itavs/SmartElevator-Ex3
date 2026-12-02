#include "smartelevator/allocation_values.hpp"
#include <cmath>
#include <limits>
#include <set>

namespace smartelevator {
bool byteLess(const std::string& a,const std::string& b) {
    return std::lexicographical_compare(a.begin(),a.end(),b.begin(),b.end(),[](unsigned char x,unsigned char y){return x<y;});
}
bool validUtf8Text(const std::string& s) {
    for(std::size_t i=0;i<s.size();) {
        auto first=static_cast<unsigned char>(s[i++]); if(first<0x80) continue;
        unsigned n; std::uint32_t v,minimum;
        if(first>=0xc2 && first<=0xdf) {n=1;v=first&31;minimum=0x80;}
        else if(first>=0xe0 && first<=0xef) {n=2;v=first&15;minimum=0x800;}
        else if(first>=0xf0 && first<=0xf4) {n=3;v=first&7;minimum=0x10000;}
        else return false;
        if(i+n>s.size()) return false;
        while(n--) {auto c=static_cast<unsigned char>(s[i++]);if((c&0xc0)!=0x80)return false;v=(v<<6)|(c&63);}
        if(v<minimum||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return false;
    }
    return true;
}
bool validFloorSet(const Floors& f) {
    if(f.range) return f.min<=f.max && std::uint64_t(f.max)-std::uint64_t(f.min)<std::uint64_t(std::numeric_limits<Floor>::max());
    return !f.values.empty() && std::is_sorted(f.values.begin(),f.values.end()) && std::adjacent_find(f.values.begin(),f.values.end())==f.values.end();
}
bool floorSubset(const Floors& a,const Floors& b) {
    if(!a.range)return std::all_of(a.values.begin(),a.values.end(),[&](Floor f){return b.contains(f);});
    if(b.range)return b.contains(a.min)&&b.contains(a.max);
    if(a.size()>b.size())return false;
    for(std::uint64_t i=0;i<a.size();++i)if(!b.contains(a.at(i)))return false;
    return true;
}
Result<void> validateConfiguration(const SimulationConfig& c) {
    auto validText=[](const std::string& s){return validUtf8Text(s);};
    if(c.seed.empty() || c.seed.size()>4096)return Error{ErrorCode::unsupported_domain,"Missing/oversized exact seed"};
    auto digits=c.seed.front()=='-'?c.seed.substr(1):c.seed;
    if(digits.empty()||digits.find_first_not_of("0123456789")!=std::string::npos || (digits.size()>1&&digits.front()=='0') || c.seed=="-0")
        return Error{ErrorCode::invalid_input,"Seed must be canonical exact integer text"};
    const auto& b=c.building;
    if(b.name.empty()||!validText(b.name)||!validFloorSet(b.floors)||b.elevators.empty())return Error{ErrorCode::invalid_input,"Invalid building"};
    if(b.address&&!validText(*b.address))return Error{ErrorCode::invalid_input,"Invalid address encoding"};
    if(b.metadata) {
        const auto& m=*b.metadata;
        if(m.lobby_floor&&!b.floors.contains(*m.lobby_floor))return Error{ErrorCode::invalid_input,"Invalid lobby"};
        if(m.building_type && *m.building_type!="office"&&*m.building_type!="residential"&&*m.building_type!="hotel"&&*m.building_type!="hospital"&&*m.building_type!="mixed")return Error{ErrorCode::invalid_input,"Invalid building type"};
        if((m.timezone&&!validText(*m.timezone))||(m.notes&&!validText(*m.notes)))return Error{ErrorCode::invalid_input,"Invalid metadata encoding"};
    }
    std::set<std::string> ids;
    for(const auto& e:b.elevators) {
        if(e.id.empty()||!validText(e.id)||!ids.insert(e.id).second||!validFloorSet(e.floors)||!floorSubset(e.floors,b.floors)||!e.floors.contains(e.initial_floor))return Error{ErrorCode::invalid_input,"Invalid elevator identity/floors"};
        for(auto v:{e.max_weight_kg,e.max_speed_floors_per_s,e.acceleration_floors_per_s2,e.boarding_time_s.mean})if(!std::isfinite(v)||v<=0)return Error{ErrorCode::invalid_input,"Invalid positive physical parameter"};
        for(auto v:{e.door_open_s,e.door_close_s,e.boarding_time_s.std,e.boarding_time_s.min})if(!std::isfinite(v)||v<0)return Error{ErrorCode::invalid_input,"Invalid nonnegative physical parameter"};
        if(!e.max_persons||e.boarding_time_s.min>e.boarding_time_s.mean)return Error{ErrorCode::invalid_input,"Invalid capacity/service distribution"};
    }
    return std::monostate{};
}
Result<void> validateRequest(const OnlineRequest& r,const SimulationConfig& c) {
    if(r.request_id.empty()||!validUtf8Text(r.request_id)||!std::isfinite(r.time_s)||r.time_s<0||r.src==r.dst||!c.building.floors.contains(r.src)||!c.building.floors.contains(r.dst))return Error{ErrorCode::invalid_input,"Invalid released Request"};
    return std::monostate{};
}
Result<OnlineRequest> allocationView(const Request& r) {
    // A conservative bridge limit; Task 7 can still serialize its wider exact domain.
    if(r.time_ms>9007199254740991ull)return Error{ErrorCode::unsupported_domain,"Generated time exceeds 8A conversion domain"};
    return OnlineRequest{r.request_id,static_cast<double>(r.time_ms)/1000.0,r.src,r.dst};
}
Result<double> travelTime(double d,double v,double a) {
    if(!std::isfinite(d)||!std::isfinite(v)||!std::isfinite(a)||d<0||v<=0||a<=0)return Error{ErrorCode::numeric,"Invalid travel input"};
    if(d==0)return 0.0;
    const auto rd=std::sqrt(d),ra=std::sqrt(a);
    // Equivalent branch test without squaring speed or multiplying d*a.
    const auto t=rd<=v/ra ? 2*(rd/ra) : d/v+v/a;
    if(!std::isfinite(t)||t<=0)return Error{ErrorCode::numeric,"Unrepresentable travel time"};
    return t;
}
Result<double> expectedService(BoardingTime b) {
    if(!std::isfinite(b.mean)||!std::isfinite(b.std)||!std::isfinite(b.min)||b.mean<=0||b.std<0||b.min<0||b.min>b.mean)return Error{ErrorCode::numeric,"Invalid service input"};
    if(b.std==0)return b.mean;
    const auto delta=b.mean-b.min,z=-delta/b.std;
    const auto cdf=0.5*std::erfc(-z/std::sqrt(2.0));
    const auto density=std::exp(-0.5*z*z)/std::sqrt(2*std::acos(-1.0));
    const auto value=b.mean-delta*cdf+b.std*density;
    if(!std::isfinite(value)||value<=0)return Error{ErrorCode::numeric,"Unrepresentable service expectation"};
    return value;
}
} // namespace smartelevator
