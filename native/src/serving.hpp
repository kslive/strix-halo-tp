#pragma once
#include "pages.hpp"
namespace st::serving {
struct Report{
    Text speeds;
    Text split;
    size_t answers=0,comparisons=0,matches=0;
};
Text hardware(const pages::List& models,const Json& counters,bool ru);
Report render(const pages::List& models,const Json& data,bool ru);
}
