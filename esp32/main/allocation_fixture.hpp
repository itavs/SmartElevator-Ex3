#pragma once
#include "smartelevator/allocation_engine.hpp"

namespace smartelevator::embedded_fixture {
// Logical diagnostic admission profile, not a measured heap ceiling.
inline constexpr CoreLimits limits{4,64,64,8192,128};
inline SimulationConfig configuration() {
    ElevatorSpec a{"A",{true,0,100,{}},0,500,5,1,1,1,1,{1,0,0}};
    auto b=a;b.id="B";b.initial_floor=5;
    return {"73129",{"Embedded diagnostic",std::nullopt,a.floors,std::nullopt,{a,b}}};
}
// Synthetic permitted input, not physical execution or a future demand scenario.
inline Result<Response> exercise() {
    auto config=configuration();AllocationEngine core(AllocationPolicy::estimated_destination,limits);
    auto configured=core.initialize(config);if(auto* e=std::get_if<Error>(&configured))return *e;
    for(const auto& car:config.building.elevators) {
        auto observed=core.observe({car.id,0,car.initial_floor,{},std::nullopt,std::nullopt});
        if(auto* e=std::get_if<Error>(&observed))return *e;
    }
    if(!core.ready())return Error{ErrorCode::not_ready,"Diagnostic core initialization failed"};
    const OnlineRequest request{"Fixture1",0,0,2};
    auto response=core.allocate(request);if(auto* e=std::get_if<Error>(&response))return *e;
    const auto& fixed=std::get<Response>(response);
    if(fixed.request_id!=request.request_id||fixed.elevator_id!="A")return Error{ErrorCode::conflict,"Diagnostic choice/correlation mismatch"};
    auto replay=core.allocate(request);if(auto* e=std::get_if<Error>(&replay))return *e;
    const auto& repeated=std::get<Response>(replay);
    if(repeated.request_id!=fixed.request_id||repeated.elevator_id!=fixed.elevator_id||core.historySize()!=1)
        return Error{ErrorCode::conflict,"Diagnostic final replay changed"};
    return response;
}
} // namespace smartelevator::embedded_fixture
