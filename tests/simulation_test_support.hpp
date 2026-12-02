#pragma once
#include "smartelevator/evidence.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
namespace simulation_test {
inline std::size_t assertions=0;
inline void check(bool v,const char* label){++assertions;if(!v)throw std::runtime_error(label);}
template<class T> void good(const T& r){if(auto* e=std::get_if<smartelevator::Error>(&r))throw std::runtime_error(e->message);++assertions;}
template<class T> void bad(const T& r){check(std::holds_alternative<smartelevator::Error>(r),"Expected explicit failure");}
inline void close(double a,double b){check(std::abs(a-b)<1e-9,"Unexpected physical numeric result");}
inline smartelevator::SimulationConfig config(){
    using namespace smartelevator;
    ElevatorSpec a{"A",{true,-2,10,{}},0,500,5,1,1,1,1,{1,0,0}};
    auto b=a;b.id="B";b.initial_floor=5;
    return {"73129",{"Physical fixture",std::nullopt,a.floors,std::nullopt,{a,b}}};
}
}
