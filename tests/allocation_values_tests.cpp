#include "smartelevator/allocation_values.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace smartelevator;
void check(bool v){if(!v)throw std::runtime_error("allocation values check");}
void close(double a,double b){check(std::abs(a-b)<1e-12);}
int main(){try{
    Result<void> success=std::monostate{};check(std::holds_alternative<std::monostate>(success));
    Result<void> error=Error{ErrorCode::invalid_input,"test"};check(std::holds_alternative<Error>(error));
    close(std::get<double>(travelTime(0,1,1)),0);
    close(std::get<double>(travelTime(1,2,2)),std::sqrt(2.0));
    close(std::get<double>(travelTime(8,1,1)),9);
    close(std::get<double>(travelTime(2,2,2)),2);
    close(std::get<double>(travelTime(2-1e-10,2,2)),2-5e-11);
    close(std::get<double>(travelTime(2+1e-10,2,2)),2+5e-11);
    close(std::get<double>(expectedService({1,0,0})),1);
    close(std::get<double>(expectedService({1,1,1})),1+1/std::sqrt(2*std::acos(-1.0)));
    close(std::get<double>(expectedService({1,1,0})),1.0833154705876863);
    check(std::holds_alternative<Error>(travelTime(1,0,1)));
    check(std::holds_alternative<Error>(travelTime(std::numeric_limits<double>::infinity(),1,1)));
    check(std::holds_alternative<Error>(travelTime(1,std::numeric_limits<double>::denorm_min(),1)));
    check(std::holds_alternative<Error>(expectedService({1,-1,0})));
    check(std::holds_alternative<OnlineRequest>(allocationView({"G",1,-1,2})));
    check(std::holds_alternative<Error>(allocationView({"G",9007199254740992ull,-1,2})));
    const auto high=std::get<OnlineRequest>(allocationView({"H",4503599627370495ull,-1,2}));
    const auto prior=std::get<OnlineRequest>(allocationView({"P",4503599627370494ull,-1,2}));
    check(prior.time_s<high.time_s);
    check(std::holds_alternative<Error>(allocationView({"W",4503599627370496ull,-1,2})));
    check(!validUtf8Text(std::string("\xc0\xaf",2)));
    check(byteLess("z",std::string("\xc3\xa9",2)));
    check(std::holds_alternative<Error>(expectedService({std::numeric_limits<double>::max(),std::numeric_limits<double>::max(),std::numeric_limits<double>::max()})));
    std::cout<<"portable value and numerical checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
