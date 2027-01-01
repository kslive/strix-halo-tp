// SPDX-License-Identifier: MIT
#include "../../experiments/engine-pairs/results.hpp"
#include "../../experiments/verified-drafts/compare.hpp"
using namespace st;
int main(){return command([]{
    const auto now=engine_pairs::direct(drafts::published());
    const auto folder=root()/"experiments/engine-pairs/results";
    auto near=[](double a,double b){require(std::abs(a-b)<1.e-7,"inconsistent rates");};
    for(const auto& item:now){
        auto data=json(folder/(item.id+".json"));
        const auto report=compare::archive(data);
        const auto& all=report.at("all");
        const auto q=schedule::paired(item);
        require(report.at("paired")==true && count(all.at("same_response"))==56 &&
                count(all.at("same_cache"))==56 && count(all.at("a").at("cached"))==0 &&
                count(all.at("a").at("passed"))==item.at("all").ok,"missing engine pairs");
        near(real(all.at("decode_change_pct")),q.decode);
        near(real(all.at("wall_change_pct")),-q.elapsed);
        near(real(all.at("a").at("median_first_s")),item.at("all").base.median_first());
        near(real(all.at("b").at("median_first_s")),item.at("all").patch.median_first());
        // Recompute the split without assuming reverse order.
        std::map<Text,std::vector<Json>> inputs;
        for(const auto& run:data.at("runs"))
            for(const auto& row:run.at("samples"))
                inputs[str(row.at("request"))].push_back(row);
        require(inputs.size()==42,"unexpected input count");
        size_t same=0;
        drafts::Pair repeats,unique;
        for(const auto& [key,rows]:inputs){
            require(key.size()==64 && (rows.size()==1 || rows.size()==2),
                    "bad input multiplicity");
            const bool fixed=rows.size()==2;
            auto& target=fixed?repeats:unique;
            for(const auto& r:rows)target.append(r.at("base"),r.at("patch"));
            if(!fixed)continue;
            auto normalized=[](Json value){
                for(auto name:{"seconds","decode_ms","first","prefill_ms"})value.erase(name);
                return value;
            };
            same+=normalized(rows.front().at("patch"))==normalized(rows.back().at("patch"));
        }
        auto check=[&](const drafts::Pair& p,const Text& name){
            const auto& g=item.at(name);
            require(g.n==28 && g.n==p.n && g.ok==p.ok && g.wins==p.wins,"bad input split");
            near(g.saved(),p.saved());
            near(g.base.rate(),p.base.rate());
            near(g.patch.rate(),p.patch.rate());
        };
        check(repeats,"fixed-input");
        check(unique,"changed-input");
        require(item.at("stable-output").n==same,"incorrect restart comparison");
        const auto bounds=engine_pairs::excluding_one(item);
        std::vector<double> omitted;
        const std::array<size_t,5> expected{16,12,14,4,10};
        size_t index=0;
        for(const auto& skip:engine_pairs::kinds){
            require(item.at(skip).n==expected.at(index++),"unexpected task count");
            double sec_a=0,sec_b=0;
            for(const auto& key:engine_pairs::kinds)if(key!=skip){
                sec_a+=item.at(key).base.seconds;
                sec_b+=item.at(key).patch.seconds;
            }
            omitted.push_back(100*(1-sec_b/sec_a));
            auto corrupt=item;
            corrupt.parts.at(skip).patch.seconds+=0.1;
            bool refused=false;
            try{(void)engine_pairs::excluding_one(corrupt);}catch(const std::exception&){refused=true;}
            require(refused,"inconsistent task totals accepted");
        }
        const auto [low,high]=std::minmax_element(omitted.begin(),omitted.end());
        near(bounds.low,*low);
        near(bounds.high,*high);
        auto bad=data;
        auto reject=[&]{
            bool refused=false;
            try{(void)engine_pairs::read(bad,item.id);}catch(const std::exception&){refused=true;}
            require(refused,"bad engine observation accepted");
            bad=data;
        };
        bad["runs"][0]["seed"]=engine_pairs::reverse;reject();
        bad["runs"][1]["order"]="AB";reject();
        bad["runs"][1]["samples"].erase(0);reject();
        bad["runs"][0]["samples"][0]["request"]=Text(64,'a');reject();
        for(auto col:{"base","patch"}){
            auto record=[&]() -> Json& {return bad["runs"][1]["samples"][4][col];};
            record()["cached"]=1;reject();
            record()["sha256"]=Text(64,'0');reject();
            record()["reason"]=Text(64,'0');reject();
            record()["decode_ms"]=0;reject();
            record()["ok"]=!record()["ok"].get<bool>();reject();
            record()["first"]=1.e6;reject();
        }
    }
    for(bool ru:{false,true}){
        auto table=engine_pairs::table(now,ru);
        require(table.find(ru?"42 разных входа":"42 distinct inputs")!=Text::npos,"missing repeat check");
        require(table.find(ru?"Без одной группы":"Excluding one group")!=Text::npos,"missing breakdown");
        for(bool phone:{false,true}){
            const auto body=engine_pairs::chart(now,ru,phone);
            require(body.starts_with("<svg xmlns=\"http://www.w3.org/2000/svg\"") &&
                    body.ends_with("</svg>\n") && body.find("</svg>")==body.size()-7,
                    "engine comparison must be a complete standalone SVG");
            require(body.find("95%")!=Text::npos,"missing uncertainty");
            for(const auto& s:now){
                require(table.find("results/"+s.id+".json")!=Text::npos &&
                        body.find(s.model)!=Text::npos &&
                        body.find(engine_pairs::pct(s.at("all").saved(),ru))!=Text::npos,
                        "missing model or measurement");
            }
        }
    }
});}
