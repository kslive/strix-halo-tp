#include "results.hpp"
namespace st {
Sample::Sample(const Json& v):
    task(str(v.at("task"))),first(real(v.at("first"))),last(real(v.at("last"))),rate(real(v.at("rate"))),tokens(count(v.at("tokens"))){
    if(v.contains("same")&&!v.at("same").is_null())same=v.at("same").get<bool>();
}
void Sample::check(u64 expected)const{
    require(!task.empty()&&tokens==expected&&expected>1,"wrong task or length");
    require(first>=0&&last>first&&rate>0,"invalid response interval");
    // Timestamps and rates are rounded independently to five decimal places.
    auto delta=(tokens-1)/rate;
    require(std::abs(delta-interval())<.000011+delta*.000006/rate,"inconsistent decode rate for "+task);
}
double Measurements::central()const{
    std::vector<double> rates;for(auto& s:samples)rates.push_back(s.rate);return median(rates);
}
double Measurements::first_ms()const{
    std::vector<double> first;for(auto& s:samples)first.push_back(s.first*1000);return median(first);
}
double Measurements::pooled()const{
    u64 n=0;double seconds=0;
    for(auto& s:samples){require(s.tokens>1&&s.interval()>0,"empty interval");n=add(n,s.tokens-1);seconds+=s.interval();}
    require(n>0&&std::isfinite(seconds)&&seconds>0,"empty speed set");return n/seconds;
}
size_t Measurements::matches()const{
    return std::count_if(samples.begin(),samples.end(),[](auto& s){return s.same.value_or(false);});
}
Measurements Measurements::group(std::initializer_list<View> prefixes)const{
    Measurements part;
    for(auto& s:samples)if(one_of(View(s.task).substr(0,s.task.find('_')),prefixes))part.samples.push_back(s);
    return part;
}
Measurements checked(const Json& rows,const Words& tasks,u64 tokens){
    require(rows.is_array()&&rows.size()==tasks.size()&&!tasks.empty(),"sample count");
    Measurements result;
    for(size_t i=0;i<tasks.size();++i){
        auto& sample=result.samples.emplace_back(rows[i]);sample.check(tokens);
        require(sample.task==tasks[i],"wrong task order");
    }
    return result;
}
Words ordered_tasks(bool reverse_only){
    auto names=keys(json(root()/"bench/prompts.json").at("fixed"));
    require(names.size()==10,"expected ten tasks");Words order;
    if(!reverse_only)order=names;
    order.insert(order.end(),names.rbegin(),names.rend());return order;
}
}
