#pragma once
#include "net.hpp"
#include <regex>
namespace station {
struct Backend{
    Text id;
    Address addr;
    bool hide=false;
    Words start;
    Text idle,health;
    std::optional<Delay> age;
    std::vector<std::pair<fs::path,std::optional<u64>>> files;
    std::optional<std::pair<fs::path,fs::path>> verification;
    std::regex matcher;
    Delay request,io,load;
    Json info;
    Backend(Text name,const Json& profile,const Json& cfg);
    bool available()const noexcept;
    std::optional<Text> active(At until)const;
    bool is_idle(At until)const;
};
bool drained(View id,View path,const Json& body);
}
