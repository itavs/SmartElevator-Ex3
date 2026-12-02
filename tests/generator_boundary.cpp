#include "smartelevator/generator.hpp"

// This executable deliberately links no JSON adapter or platform framework.
int main() {
    using namespace smartelevator;
    ElevatorSpec elevator{"Only",{false,0,0,{-3,2}},-3,500,5,1,1,1,1,{1,0,0}};
    SimulationConfig config{"123",{"Boundary check",std::nullopt,{false,0,0,{-3,2}},std::nullopt,{elevator}}};
    auto result=generateRequests(config,{2,0});
    if(auto* rows=std::get_if<std::vector<Request>>(&result)) return rows->size()==2 ? 0 : 1;
    return 1;
}
