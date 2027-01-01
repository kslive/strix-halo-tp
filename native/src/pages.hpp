// Read benchmark evidence once, then render the same data in both languages and sizes.
#pragma once
#include "results.hpp"
#include "weights.hpp"
namespace st::pages {
struct Label{View id,name,engine,link;};
struct Entry:Label{
    u64 context;
    std::optional<double> single;
    Measurements pair;
    Text profile{};
    std::optional<std::pair<u64,u64>> checks{};
    std::optional<double> gain()const{
        if(!single)return {};
        return 100*(pair.central()/ *single-1);
    }
    const char* window()const{
        switch(context){
            case 8192:return "8K";
            case 32768:return "32K";
            case 65536:return "64K";
            case 131072:return "128K";
            case 262144:return "256K";
            case 393216:return "384K";
            case 524288:return "512K";
            case 1048576:return "1M";
            default:throw std::runtime_error("unknown chart window");
        }
    }
};
using List=std::vector<Entry>;
struct Focus{
    double code,prose,before,after;
    size_t fast,pass;
};
inline View tr(bool ru,View en,View local){return ru?local:en;}
inline Text fmt(double x,bool ru=false){
    auto s=fixed(x,2);if(ru)std::replace(s.begin(),s.end(),'.',',');return s;
}
inline Text gain(const Entry& m,bool ru){
    auto g=m.gain();if(!g)return "—";return (*g>=0?"+":"")+fmt(*g,ru)+"%";
}
Measurements decode(const Json& rows,bool reverse=false);
Measurements deployment(const Json& data);
List models();
Entry glm54_api(const Json& record);
List add_glm54(List list);
Json api_snapshots();
Text deep_orders(const Json& ab,const Json& ba,bool ru);
Text deep_pairs(const Json& previous,const Json& current,bool ru,const Json* loader=nullptr,const Json* fields=nullptr,const Json* edits=nullptr);
List serving(List list,const Json& history,const Json& snapshots);
Json refreshed(Json history,const Json& snapshots);
List current(List list,const Json& evidence);
Focus focus(const Entry& ds);
Text table(const List& list,bool ru);
struct TaskSpeed{double before,after;};
using TaskRates=std::map<Text,TaskSpeed,std::less<>>;
const TaskRates& task_speeds();
Text overview(const List& list,bool ru,bool narrow);
Text response_chart(const List& list,bool ru,bool narrow);
struct Trial {
    Text name,profile;
    double a,b,d,lo,hi;
    u64 total,wins,matched;
};
using Trials=std::vector<Trial>;
Trials trials(const List& list,const Json& report,const Json& picks,View suite,View stage,View baseline="base");
Text grades(const List& list,const Json& report,const Json& picks,bool ru);
Text trial_table(const Trials& samples,bool ru);
Text draft_counts(const List& list,const Json& data,const Json& captures);
Text run_totals(const Json& data,const Json& choices,bool ru);
Text reloads(const List& list,const Json& data,const Json& report,bool ru);
Text warm_prompts(const Json& runs,const Json& report,bool ru);
Text tuning(const Json& report,const Json& choices,bool ru);
Text recipe(View model,View profile,const Json& spec);
Text qwen_controls(const List& list,const Json& report,View model,bool ru);
Text model_trials(const Json& report,View model,View profile);
Text profile_chart(const Entry& previous,const Entry& live,bool small);
Text experiment_chart(const Trials& samples,bool held,bool ru,bool narrow);
Text detail(const Entry& ds,const Focus& f,bool ru,bool narrow);
std::pair<Text,Text> detailed(const List& list,bool ru=false);
Text archive();
Text region(Text doc,View tag,View body);
Text current_asset(View doc,View stem);
Text fingerprint(View stem,View body);
Words targets(View line);
void check_table(View line,size_t& columns);
void check_links();
void publish(bool edit);
}
