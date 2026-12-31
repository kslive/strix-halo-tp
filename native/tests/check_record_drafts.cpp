// SPDX-License-Identifier: MIT
#include "../../experiments/record-drafts/chart.hpp"
using namespace st;
int main(){
    return command([]{
        const auto raw=json(root()/"experiments/record-drafts/times.json");
        const auto data=fields::check(raw);
        for(bool ru:{false,true}){
            const auto body=fields::comparison(data,ru);
            for(const auto& task:fields::names())require(body.find(task)!=Text::npos,"incomplete results");
            for(const auto& row:data)require(body.find(std::to_string(row.seed))!=Text::npos,"missing dataset");
            const auto summary=fields::table(data,ru);
            require(summary.find("sampled")!=Text::npos&&summary.find("fields")!=Text::npos,"missing comparison");
            for(bool phone:{false,true}){
                const auto svg=fields::chart(data,ru,phone);
                require(svg.starts_with("<svg ")&&svg.ends_with("</svg>\n")&&svg.find("constexpr")!=Text::npos&&
                        svg.find("SQL")!=Text::npos&&svg.find("JSON")!=Text::npos,"broken chart");
            }
        }
        require(fields::median({1,7,9,3})==5&&fields::median({4,3,7})==4,"incorrect median");
        unsigned rejected=0;
        for(size_t order=0;order<2;++order)for(size_t side=0;side<2;++side){
            for(unsigned k=0;k<37;++k){
                auto temp=raw;
                auto& p=temp.at(order);
                auto& v=p.at(side?"fields":"control");
                auto& r=v.at(order?10:0);
                auto& free=v.at(order?0:10);
                switch(k){
                    case 0: p.at("audit")=!p.at("audit").get<bool>(); break;
                    case 1: p.at("first")="test"; break;
                    case 2: p.at("seed")=0; break;
                    case 3: p["extra"]=5; break;
                    case 4: r["unexpected"]=42; break;
                    case 5: r.at("request")=Text(64,'z'); break;
                    case 6: r.at("response")=Text(63,'e'); break;
                    case 7: r.at("task")="unknown"; break;
                    case 8: r.at("tokens")=2049; break;
                    case 9: r.at("prompt")=32767; break;
                    case 10: r.at("cached")=1; break;
                    case 11: r.at("first_us")=0; break;
                    case 12: r.at("last_us")=0; break;
                    case 13: r.at("wall_us")=530000000; break;
                    case 14: r.at("spans")=2050; break;
                    case 15: r.at("offers")=2100000; break;
                    case 16: r.at("accepted")=2049; break;
                    case 17: r.at("proposed")=2100000; break;
                    case 18: r.at("hits")=2049; break;
                    case 19: r.at("by_fields")=Json::array({8,7}); break;
                    case 20: r.at("by_fields")=Json::array({2049,2050}); break;
                    case 21: r.at("by_fields")=Json::object(); break;
                    case 22: r.at("passed")=1; break;
                    case 23: r.at("finish")="invalid"; break;
                    case 24: std::swap(v.at(1),v.at(2)); break;
                    case 25: v.erase(3); break;
                    case 26: p.at("control")=p.at("fields"); break;
                    case 27: r.at("prompt")=r.at("prompt").get<u64>()+1; break;
                    case 28: free.at("tokens")=319; break;
                    case 29: free.at("finish")="stop"; break;
                    case 30: r.at("tokens")=-1; break;
                    case 31: r.at("finish")="length";r.at("passed")=true; break;
                    case 32: r.at("request")=Text(64,'7'); break;
                    case 33: r.at("first_us")=r.at("last_us").get<u64>()+1; break;
                    case 34: r.at("wall_us")=r.at("last_us").get<u64>()-1; break;
                    case 35: r.at("hits")=2;r.at("offers")=1; break;
                    case 36: temp.erase(1); break;
                }
                bool failed=false;
                try{(void)fields::check(temp);}catch(const std::exception&){failed=true;}
                require(failed,"invalid comparison accepted");++rejected;
            }
        }
        std::cout<<"checked two orders, four plots, "<<rejected<<" invalid records\n";
    });
}
