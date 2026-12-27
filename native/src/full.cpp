// Check order, length and matched output flags independently of the live comparison.
#include "replay.hpp"
namespace st::scan {
Comparison full_comparison(const Json& data,const Json& reference){
    auto order=ordered_tasks();
    auto& rows=data.at("rows");
    require(rows.is_array()&&rows.size()==40&&reference.is_array()&&reference.size()==20&&
            data.at("replay")==Json::array()&&count(data.at("checks").at("streams"))==96&&
            count(data.at("checks").at("frames"))==898,"incomplete full comparison");
    Comparison result;
    for(size_t i=0;i<order.size();++i){
        auto& ref=reference.at(i);
        require(getstr(ref,"task")==order[i]&&count(ref.at("tokens"))==320,"reference order");
        auto index=i<10?i:19-i;
        for(size_t k=0;k<2;k++){
            bool cpp=(k+index+i/10)%2;
            auto& row=rows.at(2*i+k);
            require(getstr(row,"language")== (cpp?"cpp":"direct")&&getstr(row,"task")==order[i]&&
                    count(row.at("pass"))==1+i/10&&row.at("matched").get<bool>(),"response differs or out of order");
            for(auto key:{"chars","prompt","tokens"})require(count(row.at(key))==count(ref.at(key)),"unexpected output size");
            auto first=count(row.at("first_ns")),last=count(row.at("last_ns"));
            require(first&&last>first&&count(row.at("chunks"))&&count(row.at("bytes"))&&
                    getstr(row,"finish")=="length"&&!count(row.at("reason_chars")),"invalid full timing");
            Json sample={{"first",first/1.e9},{"last",last/1.e9},{"rate",319.e9/(last-first)},
                         {"tokens",320},{"task",order[i]},{"same",true}};
            auto& group=cpp?result.scanner:result.direct;
            group.samples.emplace_back(sample).check(320);
        }
        result.wins+=result.scanner.samples.back().rate>result.direct.samples.back().rate;
    }
    return result;
}
Comparison full_comparison(){
    auto data=json(root()/"experiments/stream-languages/deepseek-full.json");
    auto ref=json(root()/"models/deepseek-v41-flash/speed-1m.json");
    require(!ref.at("thinking").get<bool>()&&count(ref.at("context"))==1048576&&
            getstr(ref,"spec")=="dspark","unexpected baseline");
    return full_comparison(data,ref.at("speed"));
}
}
