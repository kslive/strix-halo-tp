#include "events.hpp"
namespace st {
namespace {
bool filled(const Json& value){
    if(value.is_string())return !value.get_ref<const Text&>().empty();
    return (value.is_array()||value.is_object())&&!value.empty();
}
void observe(void* ctx,const unsigned char* data,size_t n)noexcept{
    auto& seen=*static_cast<Events*>(ctx);seen.event=true;
    View line(reinterpret_cast<const char*>(data),n);
    if(seen.output&&line.find("\"timings\"")==View::npos)return;
    try{
        auto value=parse_json(line);
        if(value.contains("timings")){
            auto& timing=value.at("timings");
            if(timing.contains("predicted_per_second")&&timing.at("predicted_per_second").is_number()){
                auto rate=real(timing.at("predicted_per_second"));
                if(rate>0&&rate<1.e7)seen.rate=rate;
            }
        }
        if(seen.output||!value.contains("choices")||!value.at("choices").is_array())return;
        for(auto& c:value.at("choices")){
            if(!c.contains("delta"))continue;
            auto& d=c.at("delta");
            for(auto key:{"content","reasoning","reasoning_content","function_call","tool_calls"})
                if(d.contains(key)&&filled(d.at(key))){seen.output=true;return;}
        }
    }catch(...){
        // Metadata is optional. A malformed record must never stop byte forwarding.
    }
}
}
void Events::push(View data)noexcept{
    station_scan(&state,reinterpret_cast<const unsigned char*>(data.data()),data.size(),this,observe);
}
}
