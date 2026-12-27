// Offline validators for the published experiments. All paths are relative to the checkout.
#pragma once
#include "bench.hpp"
#include "results.hpp"
#include "weights.hpp"
namespace st::lab {
inline fs::path directory(View id){
    require(identifier(id),"invalid experiment name");
    if(id==mini||id==q4)return model_dir(id);
    return root()/(id=="strix"?"engines":"experiments")/id;
}
inline Json read(View id,View name="runs.json"){return json(directory(id)/name);}
inline Text guide(View id){return read_file(directory(id)/"README.md");}
inline double number(const Json& row,View key){return real(row.at(key));}
inline u64 num(const Json& row,View key){return count(row.at(key));}
inline bool flag(const Json& row,View key){return row.at(key).get<bool>();}
inline void has(const Text& text,View needle){require(text.find(needle)!=Text::npos,"missing statement "+Text(needle));}
inline void length(const Json& a,size_t n){require(a.is_array()&&a.size()==n,"unexpected list length");}
inline size_t checks(const Json& a,size_t n=24){
    length(a,n);size_t correct=0;for(auto& x:a)correct+=x.get<bool>();return correct;
}
inline Words labels(const Json& rows,View key="task"){
    require(rows.is_array(),"expected rows");Words v;
    for(auto& row:rows)v.push_back(str(row.at(key)));
    return v;
}
inline std::vector<double> field(const Json& rows,View key="rate"){
    std::vector<double> v;for(auto& row:rows)v.push_back(number(row,key));
    return v;
}
inline double sum(const std::vector<double>& v){return std::accumulate(v.begin(),v.end(),0.);}
inline double mean(const std::vector<double>& v){require(!v.empty(),"no samples");return sum(v)/v.size();}
inline void sizes(const Json& rows,View key,u64 expected){
    for(auto& row:rows)require(num(row,key)==expected,"unexpected count "+Text(key));
}
inline double gain(double a,double b){require(a>0&&b>0,"invalid ratio");return 100*(b/a-1);}
inline Text f(double value,int decimals=2){return fixed(value,decimals);}
void validate_trials(View id,const Json& trials,std::ostream& out);
void width();
void budgets(std::ostream& out);
void footprint(const Json& manifest,const fs::path& dir,std::ostream& out);
Words compile_args(const Text& commands,const fs::path& source,const fs::path& test,
                   const fs::path& binary,const fs::path& rocm,bool sweep);
void kernel_check(View id,Words options);
void kernels(View id,const Json& data,std::ostream& out);
void dflash(const Json& data,const Json& original,View steps,std::ostream& out);
void mini_graphs(const Json& data,std::ostream& out);
void overlays(View id,const Json& data,std::ostream& out);
void csv_report(View id,View data,const Text& page,std::ostream& out);
void transport(const Json& trials,std::ostream& out);
void rebuild(const Json& run,const Json& reference,std::ostream& out);
}
