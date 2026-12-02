#pragma once
#include "smartelevator/run_coordinator.hpp"
#include <iomanip>
#include <sstream>

namespace simulation_test {
inline std::string fullTrace(const smartelevator::RunResult& r){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(17);
    s<<int(r.outcome)<<'|'<<r.reason<<'|'<<r.finished_s<<'|'<<r.evaluation.originals<<'|'<<r.evaluation.completed<<'|'<<r.evaluation.infeasible<<'|'<<r.evaluation.partial_sum_s<<'|';
    if(r.evaluation.total_s)s<<*r.evaluation.total_s;
    s<<'\n';
    for(const auto& e:r.journal.records())s<<int(e.kind)<<'|'<<e.occurred_s<<'|'<<e.observed_s<<'|'<<e.physical_id<<'|'<<(e.trip?std::to_string(*e.trip):"-")<<'|'<<e.attempt_id<<'|'<<e.elevator_id<<'|'<<e.floor<<'\n';
    for(const auto& p:r.registry.trips()){s<<p.original.request_id<<'|'<<p.original.time_ms<<'|'<<p.original.src<<'|'<<p.original.dst<<'|'<<p.weight_kg<<'|'<<p.latent<<'|'<<p.infeasible<<'|';if(p.destination_s)s<<*p.destination_s;s<<'|';if(p.exit_s)s<<*p.exit_s;s<<'\n';}
    for(const auto& pair:r.registry.attempts()){const auto& a=pair.second;s<<pair.first<<'|'<<a.request.time_s<<'|'<<a.trip<<'|'<<int(a.stage)<<'|'<<(a.elevator?*a.elevator:"-")<<'\n';}
    for(const auto& e:r.final_states){s<<e.elevator_id<<'|'<<e.time_s<<'|'<<e.floor<<'|';for(auto f:e.queue)s<<f<<',';s<<'|'<<(e.persons?std::to_string(*e.persons):"-")<<'|';if(e.load_kg)s<<*e.load_kg;s<<'\n';}
    return s.str();
}
inline std::uint64_t traceDigest(const std::string& text){std::uint64_t hash=14695981039346656037ull;for(unsigned char b:text){hash^=b;hash*=1099511628211ull;}return hash;}
}
