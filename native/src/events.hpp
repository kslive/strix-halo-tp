#pragma once
#include "common.hpp"
#include "../events/src/sse.hpp"
namespace st {
struct Events{
    Scan state{};
    bool event=false,output=false;
    std::optional<double> rate;
    Events(){state.boundary=1;}
    void push(View bytes)noexcept;
    bool done()const{return state.done!=0;}
    bool safe()const{return state.boundary&&!done();}
};
}
