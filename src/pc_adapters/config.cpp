#include "smartelevator/config.hpp"
#include "json.hpp"
#include <cmath>
#include <fstream>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace smartelevator {
namespace {
struct Failure { Error error; };
[[noreturn]] void fail(std::string s, ErrorCode c = ErrorCode::invalid_input) { throw Failure{{c, std::move(s)}}; }
struct Node {
    enum Kind { null, boolean, number, string, object, array } kind = null;
    std::string text;
    std::map<std::string, Node> fields;
    std::vector<Node> items;
};
// SAX consumer, not a JSON lexer/parser. Preserve numeric lexemes before conversion.
struct Sax : nlohmann::json_sax<nlohmann::json> {
    Node root;
    std::vector<Node*> stack;
    std::string key_name, diagnostic;
    ErrorCode parse_code = ErrorCode::invalid_input;
    std::size_t nodes = 0;
    Node* add(Node n) {
        if (++nodes > 100000) fail("JSON node budget exceeded", ErrorCode::resource_limit);
        if (stack.empty()) { root = std::move(n); return &root; }
        auto* p = stack.back();
        if (p->kind == Node::array) { p->items.push_back(std::move(n)); return &p->items.back(); }
        auto result = p->fields.emplace(key_name, std::move(n));
        if (!result.second) fail("Duplicate JSON key: " + key_name);
        return &result.first->second;
    }
    bool scalar(Node::Kind k, std::string s = {}) { Node n; n.kind=k; n.text=std::move(s); add(std::move(n)); return true; }
    bool null() override { return scalar(Node::null); }
    bool boolean(bool) override { return scalar(Node::boolean); }
    bool number_integer(number_integer_t v) override { return scalar(Node::number,std::to_string(v)); }
    bool number_unsigned(number_unsigned_t v) override { return scalar(Node::number,std::to_string(v)); }
    bool number_float(number_float_t, const string_t& raw) override { return scalar(Node::number,raw); }
    bool string(string_t& s) override { return scalar(Node::string,s); }
    bool binary(binary_t&) override { return false; }
    bool key(string_t& s) override { key_name=s; return true; }
    bool start(Node::Kind k) {
        if (stack.size() >= 32) fail("JSON nesting budget exceeded", ErrorCode::resource_limit);
        Node n; n.kind=k; stack.push_back(add(std::move(n))); return true;
    }
    bool start_object(std::size_t) override { return start(Node::object); }
    bool start_array(std::size_t) override { return start(Node::array); }
    bool end_object() override { stack.pop_back(); return true; }
    bool end_array() override { stack.pop_back(); return true; }
    bool parse_error(std::size_t, const std::string&, const nlohmann::detail::exception& e) override {
        diagnostic=e.what();
        if(e.id==406) parse_code=ErrorCode::unsupported_domain;
        return false;
    }
};
std::string integer(std::string token) {
    bool negative = !token.empty() && token.front()=='-';
    if (negative) token.erase(0,1);
    auto ep=token.find_first_of("eE");
    int exponent=0;
    if (ep!=std::string::npos) {
        auto exp=token.substr(ep+1);
        try { exponent=std::stoi(exp); } catch (...) { fail("Numeric exponent unsupported",ErrorCode::unsupported_domain); }
        if (exponent < -4096 || exponent > 4096) fail("Numeric exponent unsupported",ErrorCode::unsupported_domain);
        token.resize(ep);
    }
    auto dot=token.find('.');
    if (dot!=std::string::npos) { exponent-=int(token.size()-dot-1); token.erase(dot,1); }
    if (token.empty() || token.find_first_not_of("0123456789")!=std::string::npos) fail("Expected integer number");
    if (token.find_first_not_of('0')==std::string::npos) return "0";
    while (exponent<0) {
        if (token.empty() || token.back()!='0') fail("Expected mathematical integer");
        token.pop_back(); ++exponent;
    }
    if (token.size()+std::size_t(exponent)>4096) fail("Integer digit budget exceeded",ErrorCode::resource_limit);
    token.append(std::size_t(exponent),'0');
    token.erase(0,token.find_first_not_of('0'));
    return (negative?"-":"")+token;
}
void object(const Node& n, std::initializer_list<const char*> required, std::initializer_list<const char*> optional={}) {
    if (n.kind!=Node::object) fail("Expected object");
    std::set<std::string> allowed;
    for (auto k:required) { allowed.insert(k); if (!n.fields.count(k)) fail("Missing field: "+std::string(k)); }
    for (auto k:optional) allowed.insert(k);
    for (const auto& kv:n.fields) if (!allowed.count(kv.first)) fail("Unknown field: "+kv.first);
}
const Node& field(const Node& n,const char* k) { return n.fields.at(k); }
std::string text(const Node& n,bool nonempty=false) {
    if (n.kind!=Node::string || (nonempty && n.text.empty())) fail("Expected string" );
    return n.text;
}
std::string exact(const Node& n) { if(n.kind!=Node::number) fail("Expected numeric integer"); return integer(n.text); }
Floor floorValue(const Node& n) {
    auto s=exact(n);
    try { std::size_t end=0; auto v=std::stoll(s,&end); if(end!=s.size()) fail("Integer conversion"); return v; }
    catch(const std::out_of_range&) { fail("Integer exceeds signed 64-bit supported domain",ErrorCode::unsupported_domain); }
}
std::uint64_t count(const Node& n, bool positive=false) {
    auto s=exact(n); if(s.front()=='-') fail("Negative count");
    try { auto v=std::stoull(s); if(positive && !v) fail("Count must be positive"); return v; }
    catch(const std::out_of_range&) { fail("Count exceeds unsigned 64-bit supported domain",ErrorCode::unsupported_domain); }
}
double real(const Node& n,bool positive=false) {
    if(n.kind!=Node::number) fail("Expected numeric parameter");
    std::istringstream in(n.text); in.imbue(std::locale::classic()); double v=0; in>>v;
    if(in.fail() || !std::isfinite(v)) fail("Numeric parameter outside binary64 supported domain",ErrorCode::unsupported_domain);
    // Do not silently turn a nonzero tiny decimal into zero.
    auto mantissa=n.text.substr(0,n.text.find_first_of("eE"));
    if(v==0 && mantissa.find_first_of("123456789")!=std::string::npos) fail("Numeric underflow",ErrorCode::unsupported_domain);
    if(v<0 || (positive && v==0)) fail("Numeric parameter out of contract range");
    return v;
}
// Exact comparison of nonnegative JSON decimals, before binary64 rounding.
bool decimalGreater(std::string a, std::string b) {
    auto normalize=[](std::string s) {
        if(s.front()=='-') s.erase(0,1); // negative zero is allowed here
        auto ep=s.find_first_of("eE"); int exp=0;
        if(ep!=std::string::npos) { exp=std::stoi(s.substr(ep+1)); s.resize(ep); }
        auto dot=s.find('.');
        if(dot!=std::string::npos) { exp-=int(s.size()-dot-1); s.erase(dot,1); }
        auto start=s.find_first_not_of('0');
        if(start==std::string::npos) return std::pair<int,std::string>{std::numeric_limits<int>::min(),"0"};
        s.erase(0,start); return std::pair<int,std::string>{exp+int(s.size()),s};
    };
    auto x=normalize(std::move(a)), y=normalize(std::move(b));
    if(x.first!=y.first) return x.first>y.first;
    auto length=std::max(x.second.size(),y.second.size());
    x.second.resize(length,'0'); y.second.resize(length,'0');
    return x.second>y.second;
}
Floors floors(const Node& n) {
    Floors f;
    if(n.kind==Node::object) {
        object(n,{"min","max"}); f.range=true; f.min=floorValue(field(n,"min")); f.max=floorValue(field(n,"max"));
        if(f.max<f.min) fail("Reversed floor range");
        auto distance=std::uint64_t(f.max)-std::uint64_t(f.min);
        if(distance>=std::uint64_t(std::numeric_limits<Floor>::max())) fail("Floor cardinality unsupported",ErrorCode::unsupported_domain);
    } else {
        if(n.kind!=Node::array || n.items.empty()) fail("Expected nonempty floor array or range");
        for(const auto& v:n.items) f.values.push_back(floorValue(v));
        std::sort(f.values.begin(),f.values.end());
        if(std::adjacent_find(f.values.begin(),f.values.end())!=f.values.end()) fail("Duplicate floor");
    }
    return f;
}
bool subset(const Floors& a,const Floors& b) {
    if(!a.range) return std::all_of(a.values.begin(),a.values.end(),[&](Floor x){return b.contains(x);});
    if(b.range) return b.contains(a.min) && b.contains(a.max);
    if(a.size()>b.size()) return false;
    for(std::uint64_t i=0;i<a.size();++i) if(!b.contains(a.at(i))) return false;
    return true;
}
SimulationConfig decode(const Node& n) {
    object(n,{"seed","building"}); SimulationConfig c; c.seed=exact(field(n,"seed"));
    const auto& b=field(n,"building"); object(b,{"name","floors","elevators"},{"address","metadata"});
    c.building.name=text(field(b,"name"),true); c.building.floors=floors(field(b,"floors"));
    if(b.fields.count("address")) c.building.address=text(field(b,"address"));
    if(b.fields.count("metadata")) {
        const auto& m=field(b,"metadata"); object(m,{}, {"building_type","lobby_floor","occupants","timezone","notes"});
        BuildingMetadata meta;
        if(m.fields.count("building_type")) {
            auto s=text(field(m,"building_type"));
            if(s!="office" && s!="residential" && s!="hotel" && s!="hospital" && s!="mixed") fail("Invalid building type");
            meta.building_type=s;
        }
        if(m.fields.count("lobby_floor")) { meta.lobby_floor=floorValue(field(m,"lobby_floor")); if(!c.building.floors.contains(*meta.lobby_floor)) fail("Lobby outside building"); }
        if(m.fields.count("occupants")) meta.occupants=count(field(m,"occupants"));
        if(m.fields.count("timezone")) meta.timezone=text(field(m,"timezone"));
        if(m.fields.count("notes")) meta.notes=text(field(m,"notes"));
        c.building.metadata=std::move(meta);
    }
    const auto& es=field(b,"elevators"); if(es.kind!=Node::array || es.items.empty()) fail("Expected nonempty fleet");
    std::set<std::string> ids;
    for(const auto& e:es.items) {
        object(e,{"id","floors","initial_floor","max_weight_kg","max_persons","door_open_s","door_close_s","max_speed_floors_per_s","acceleration_floors_per_s2","boarding_time_s"});
        ElevatorSpec v; v.id=text(field(e,"id"),true); if(!ids.insert(v.id).second) fail("Duplicate elevator ID");
        v.floors=floors(field(e,"floors")); v.initial_floor=floorValue(field(e,"initial_floor"));
        if(!subset(v.floors,c.building.floors) || !v.floors.contains(v.initial_floor)) fail("Invalid elevator floor relationship");
        v.max_weight_kg=real(field(e,"max_weight_kg"),true); v.max_persons=count(field(e,"max_persons"),true);
        v.door_open_s=real(field(e,"door_open_s")); v.door_close_s=real(field(e,"door_close_s"));
        v.max_speed_floors_per_s=real(field(e,"max_speed_floors_per_s"),true); v.acceleration_floors_per_s2=real(field(e,"acceleration_floors_per_s2"),true);
        const auto& bt=field(e,"boarding_time_s"); object(bt,{"mean","std","min"});
        v.boarding_time_s={real(field(bt,"mean"),true),real(field(bt,"std")),real(field(bt,"min"))};
        if(decimalGreater(field(bt,"min").text,field(bt,"mean").text)) fail("Boarding min exceeds mean");
        c.building.elevators.push_back(std::move(v));
    }
    return c;
}
} // namespace
Floor Floors::at(std::uint64_t i) const {
    if(i>=size()) throw std::out_of_range("Floor index");
    if(!range) return values.at(std::size_t(i));
    return min+static_cast<Floor>(i); // cardinality <= INT64_MAX, result <= max
}
Result<std::string> canonicalInteger(std::string_view token) {
    try { return integer(std::string(token)); } catch(const Failure& f) { return f.error; }
}
Result<SimulationConfig> decodeConfig(std::string_view input) {
    try {
        if(input.size()>1024*1024) fail("Configuration exceeds 1 MiB input budget",ErrorCode::resource_limit);
        Sax sax;
        if(!nlohmann::json::sax_parse(input.begin(),input.end(),&sax))
            fail("JSON parse: "+sax.diagnostic,sax.parse_code);
        return decode(sax.root);
    } catch(const Failure& f) { return f.error; }
      catch(const std::bad_alloc&) { return Error{ErrorCode::resource_limit,"Configuration memory exhausted"}; }
}
Result<SimulationConfig> loadConfig(const std::string& path) {
    std::ifstream in(path,std::ios::binary); if(!in) return Error{ErrorCode::io,"Cannot open configuration"};
    std::string s; char buffer[4096];
    while(in.read(buffer,sizeof(buffer)) || in.gcount()) {
        s.append(buffer,std::size_t(in.gcount()));
        if(s.size()>1024*1024) return Error{ErrorCode::resource_limit,"Configuration exceeds 1 MiB input budget"};
    }
    if(in.bad()) return Error{ErrorCode::io,"Cannot read configuration"};
    return decodeConfig(s);
}
} // namespace smartelevator
