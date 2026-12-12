#include "smartelevator/scenario_source.hpp"
#include <new>
#include <set>
#include <string_view>

namespace smartelevator {
Result<void> validateOriginalCohort(const std::vector<Request>& originals,const SimulationConfig& config,
                                    std::size_t original_limit) {
    if(originals.size()>original_limit)return Error{ErrorCode::resource_limit,"Original cohort admission limit exceeded"};
    try {
        auto owned_config=config;
        if(!owned_config.building.floors.range)std::sort(owned_config.building.floors.values.begin(),owned_config.building.floors.values.end());
        for(auto& e:owned_config.building.elevators)if(!e.floors.range)std::sort(e.floors.values.begin(),e.floors.values.end());
        auto valid=validateConfiguration(owned_config);if(auto* error=std::get_if<Error>(&valid))return *error;
        std::set<std::string_view> ids;
        const Request* previous=nullptr;
        for(std::size_t i=0;i<originals.size();++i) {
            const auto& r=originals[i];
            auto atRecord=[&](Error error) {
                error.message="Request record "+std::to_string(i+1)+": "+error.message;
                return error;
            };
            if(previous&&r.time_ms==previous->time_ms&&previous->request_id==r.request_id)
                return atRecord({ErrorCode::invalid_input,"Duplicate original request ID at the same time"});
            if(previous&&(r.time_ms<previous->time_ms||(r.time_ms==previous->time_ms&&!byteLess(previous->request_id,r.request_id))))
                return atRecord({ErrorCode::invalid_input,"Original cohort must be ordered by time then unsigned UTF-8 ID"});
            if(!ids.insert(r.request_id).second)return atRecord({ErrorCode::conflict,"Duplicate original request ID"});
            auto online=allocationView(r);if(auto* error=std::get_if<Error>(&online))return atRecord(*error);
            auto request=validateRequest(std::get<OnlineRequest>(online),owned_config);if(auto* error=std::get_if<Error>(&request))return atRecord(*error);
            bool eligible=false;
            for(const auto& e:owned_config.building.elevators)if(e.floors.contains(r.src)&&e.floors.contains(r.dst)){eligible=true;break;}
            if(!eligible)return atRecord({ErrorCode::infeasible,"Original request has no structurally eligible elevator"});
            previous=&r;
        }
        return std::monostate{};
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Original cohort preparation failed; no partial cohort accepted"};}
}
Result<void> ScenarioSource::load(const std::vector<Request>& originals,const SimulationConfig& config) {
    if(loaded_)return Error{ErrorCode::conflict,"Original cohort is immutable for this run"};
    auto valid=validateOriginalCohort(originals,config,limit_);
    if(auto* error=std::get_if<Error>(&valid))return *error;
    try {
        auto copy=originals;
        originals_=std::move(copy);loaded_=true;
        return std::monostate{};
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Original cohort preparation failed; no partial cohort accepted"};}
}
Result<std::optional<OnlineRequest>> ScenarioSource::releaseNext(std::uint64_t boundary_ms) {
    if(!loaded_)return Error{ErrorCode::not_ready,"Original cohort is not loaded"};
    if(boundary_&&boundary_ms<*boundary_)return Error{ErrorCode::invalid_input,"Release boundary regressed"};
    if(cursor_==originals_.size()||originals_[cursor_].time_ms>boundary_ms){boundary_=boundary_ms;return std::optional<OnlineRequest>{};}
    try {
        auto view=allocationView(originals_[cursor_]);if(auto* error=std::get_if<Error>(&view))return *error;
        std::optional<OnlineRequest> released{std::move(std::get<OnlineRequest>(view))};
        ++cursor_;boundary_=boundary_ms;
        return released;
    }catch(const std::bad_alloc&){return Error{ErrorCode::resource_limit,"Release failed; original cursor retained"};}
}
} // namespace smartelevator
