#include "smartelevator/generator.hpp"
#include <limits>
#include <locale>
#include <set>
#include <sstream>

namespace smartelevator {
namespace {
class Random {
    std::uint64_t state = 14695981039346656037ull;
public:
    explicit Random(const std::string& seed) {
        for(unsigned char b:std::string("SmartElevator-Task7-v1:")+seed) { state^=b; state*=1099511628211ull; }
    }
    std::uint64_t next() {
        auto z=(state+=0x9e3779b97f4a7c15ull);
        z=(z^(z>>30))*0xbf58476d1ce4e5b9ull;
        z=(z^(z>>27))*0x94d049bb133111ebull;
        return z^(z>>31);
    }
    std::uint64_t bounded(std::uint64_t n) {
        const auto threshold=(std::uint64_t(0)-n)%n;
        for(;;) { auto x=next(); if(x>=threshold) return x%n; }
    }
};
bool validFloors(const Floors& f) {
    if(f.range) return f.min<=f.max && (std::uint64_t(f.max)-std::uint64_t(f.min))<std::uint64_t(std::numeric_limits<Floor>::max());
    return !f.values.empty() && std::is_sorted(f.values.begin(),f.values.end()) && std::adjacent_find(f.values.begin(),f.values.end())==f.values.end();
}
bool subset(const Floors& a,const Floors& b) {
    if(!a.range) return std::all_of(a.values.begin(),a.values.end(),[&](Floor x){return b.contains(x);});
    if(b.range) return b.contains(a.min) && b.contains(a.max);
    if(a.size()>b.size()) return false;
    for(std::uint64_t i=0;i<a.size();++i) if(!b.contains(a.at(i))) return false;
    return true;
}
bool canonicalLess(const Request& a,const Request& b) {
    if(a.time_ms!=b.time_ms) return a.time_ms<b.time_ms;
    return std::lexicographical_compare(a.request_id.begin(),a.request_id.end(),b.request_id.begin(),b.request_id.end(),
        [](unsigned char x,unsigned char y){return x<y;});
}
std::string timeText(std::uint64_t ms) {
    auto fraction=std::to_string(ms%1000);
    return std::to_string(ms/1000)+"."+std::string(3-fraction.size(),'0')+fraction;
}
bool validUtf8(const std::string& s) {
    for(std::size_t i=0;i<s.size();) {
        auto first=static_cast<unsigned char>(s[i++]);
        if(first<0x80) continue;
        unsigned length=0; std::uint32_t value=0, minimum=0;
        if(first>=0xc2 && first<=0xdf) {length=1;value=first&31;minimum=0x80;}
        else if(first>=0xe0 && first<=0xef) {length=2;value=first&15;minimum=0x800;}
        else if(first>=0xf0 && first<=0xf4) {length=3;value=first&7;minimum=0x10000;}
        else return false;
        if(i+length>s.size()) return false;
        while(length--) {auto c=static_cast<unsigned char>(s[i++]);if((c&0xc0)!=0x80) return false;value=(value<<6)|(c&63);}
        if(value<minimum || value>0x10ffff || (value>=0xd800 && value<=0xdfff)) return false;
    }
    return true;
}
}
Result<std::uint64_t> parseRequestCount(std::string_view s) {
    if(s.empty()) return Error{ErrorCode::invalid_input,"Empty unsigned integer"};
    std::uint64_t v=0;
    for(char c:s) {
        if(c<'0'||c>'9') return Error{ErrorCode::invalid_input,"Expected decimal unsigned integer"};
        auto d=std::uint64_t(c-'0');
        if(v>(std::numeric_limits<std::uint64_t>::max()-d)/10) return Error{ErrorCode::unsupported_domain,"Unsigned integer overflow"};
        v=v*10+d;
    }
    return v;
}
Result<std::uint64_t> parseHorizonMilliseconds(std::string_view s) {
    auto dot=s.find('.'); auto whole=parseRequestCount(s.substr(0,dot));
    if(auto* e=std::get_if<Error>(&whole)) return *e;
    std::uint64_t fraction=0;
    if(dot!=std::string_view::npos) {
        auto f=s.substr(dot+1);
        if(f.empty() || f.size()>3) return Error{ErrorCode::invalid_input,"Horizon requires 0-3 decimal places"};
        auto part=parseRequestCount(f); if(auto* e=std::get_if<Error>(&part)) return *e;
        fraction=std::get<std::uint64_t>(part);
        for(auto i=f.size();i<3;++i) fraction*=10;
    }
    auto seconds=std::get<std::uint64_t>(whole);
    constexpr auto maximum=std::numeric_limits<std::uint64_t>::max()-1;
    if(seconds>(maximum-fraction)/1000) return Error{ErrorCode::unsupported_domain,"Horizon millisecond conversion overflow"};
    return seconds*1000+fraction;
}
Result<std::vector<Request>> generateRequests(const SimulationConfig& config,GenerationSettings settings) {
    try {
        if(settings.count>maxGeneratedRequests) return Error{ErrorCode::resource_limit,"Request count exceeds explicit 1000000-row budget"};
        if(settings.horizon_ms==std::numeric_limits<std::uint64_t>::max()) return Error{ErrorCode::unsupported_domain,"Inclusive horizon bound overflows"};
        if(config.seed.empty() || !validFloors(config.building.floors) || config.building.elevators.empty()) return Error{ErrorCode::invalid_input,"Invalid typed configuration; decode and validate first"};
        std::vector<const ElevatorSpec*> candidates;
        for(const auto& e:config.building.elevators) {
            if(!validFloors(e.floors) || !subset(e.floors,config.building.floors) || !e.floors.contains(e.initial_floor))
                return Error{ErrorCode::invalid_input,"Invalid service floors/initial position"};
            if(e.floors.size()>=2) candidates.push_back(&e);
        }
        if(settings.count && candidates.empty()) return Error{ErrorCode::infeasible,"No elevator serves two distinct floors"};
        Random random(config.seed); std::vector<Request> requests; requests.reserve(std::size_t(settings.count));
        const auto width=std::to_string(settings.count).size();
        for(std::uint64_t i=0;i<settings.count;++i) {
            const auto time=random.bounded(settings.horizon_ms+1);
            const auto& f=candidates[std::size_t(random.bounded(candidates.size()))]->floors;
            const auto source=random.bounded(f.size());
            auto destination=random.bounded(f.size()-1); if(destination>=source) ++destination;
            auto number=std::to_string(i+1);
            requests.push_back({"G"+std::string(width-number.size(),'0')+number,time,f.at(source),f.at(destination)});
        }
        std::sort(requests.begin(),requests.end(),canonicalLess);
        return requests;
    } catch(const std::bad_alloc&) { return Error{ErrorCode::resource_limit,"Generation memory exhausted"}; }
}
Result<std::string> requestsCsv(const std::vector<Request>& requests) {
    try {
        if(requests.size()>maxGeneratedRequests) return Error{ErrorCode::resource_limit,"CSV row budget exceeded"};
        if(!std::is_sorted(requests.begin(),requests.end(),canonicalLess)) return Error{ErrorCode::invalid_input,"CSV input is not canonical"};
        std::set<std::string> ids;
        std::string output="request_id,time_s,src,dst\n";
        for(const auto& r:requests) {
            if(r.src==r.dst || r.request_id.empty() || !validUtf8(r.request_id) || !ids.insert(r.request_id).second) return Error{ErrorCode::invalid_input,"Invalid or duplicate Request"};
            // Generated IDs are ASCII. Accept safe UTF-8 identifiers via proper CSV quoting.
            std::string id="\"";
            for(char c:r.request_id) { if(c=='\"') id+='\"'; id+=c; }
            id+='\"';
            output+=id+","+timeText(r.time_ms)+","+std::to_string(r.src)+","+std::to_string(r.dst)+"\n";
        }
        return output;
    } catch(const std::bad_alloc&) { return Error{ErrorCode::resource_limit,"CSV memory exhausted"}; }
}
Result<std::size_t> writeRequestsCsv(std::ostream& out,const std::vector<Request>& requests) {
    auto csv=requestsCsv(requests); if(auto* error=std::get_if<Error>(&csv)) return *error;
    const auto& bytes=std::get<std::string>(csv);
    out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    if(!out) return Error{ErrorCode::io,"CSV output write failed"};
    return bytes.size();
}
} // namespace smartelevator
