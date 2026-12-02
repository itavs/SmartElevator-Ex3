#include "smartelevator/simulation_values.hpp"
#include <cmath>

namespace smartelevator {
Result<void> validateRunSettings(const RunSettings& s) {
    if(!std::isfinite(s.passenger_weight_kg)||s.passenger_weight_kg<=0||!s.max_events||!s.max_attempts||!s.max_stops||
       !std::isfinite(s.max_time_s)||s.max_time_s<=0||s.max_time_s>1e9||
       (s.cutoff_s&&(!std::isfinite(*s.cutoff_s)||*s.cutoff_s<0||*s.cutoff_s>s.max_time_s)))
        return Error{ErrorCode::invalid_input,"Invalid explicit run settings or unsupported time range"};
    return std::monostate{};
}
Result<double> addTime(double now,double duration,double maximum) {
    if(!std::isfinite(now)||!std::isfinite(duration)||now<0||duration<0||duration>maximum-now)
        return Error{ErrorCode::numeric,"Physical event time exceeds supported run range"};
    const double sum=now+duration;
    if(!std::isfinite(sum)||(duration>0&&sum<=now))return Error{ErrorCode::numeric,"Positive duration cannot advance binary64 time"};
    return sum;
}
Result<double> serviceLatent(const std::string& seed,const std::string& id) {
    // FNV-1a bytes, length-delimited fields, then two SplitMix64 words.
    std::uint64_t state=14695981039346656037ull;
    const auto material=std::string("SmartElevator-Service-v1:")+std::to_string(seed.size())+":"+seed+":"+std::to_string(id.size())+":"+id;
    for(unsigned char b:material){state^=b;state*=1099511628211ull;}
    auto next=[&](){auto z=(state+=0x9e3779b97f4a7c15ull);z=(z^(z>>30))*0xbf58476d1ce4e5b9ull;z=(z^(z>>27))*0x94d049bb133111ebull;return z^(z>>31);};
    // 52-bit midpoint uniforms are strictly inside (0,1), including extreme words.
    const double u1=(static_cast<double>(next()>>12)+0.5)/4503599627370496.0;
    const double u2=(static_cast<double>(next()>>12)+0.5)/4503599627370496.0;
    const double z=std::sqrt(-2*std::log(u1))*std::cos(2*std::acos(-1.0)*u2);
    if(!std::isfinite(z))return Error{ErrorCode::numeric,"Service normal transform failed"};
    return z;
}
Result<double> serviceDuration(double z,BoardingTime p) {
    if(!std::isfinite(z)||!std::isfinite(p.mean)||p.mean<=0||!std::isfinite(p.std)||p.std<0||!std::isfinite(p.min)||p.min<0||p.min>p.mean)
        return Error{ErrorCode::invalid_input,"Invalid service transform"};
    const double value=p.mean+p.std*z;
    if(!std::isfinite(value))return Error{ErrorCode::numeric,"Service sample overflow"};
    return std::max(p.min,value);
}
} // namespace smartelevator
