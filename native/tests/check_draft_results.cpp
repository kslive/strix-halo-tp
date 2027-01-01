// SPDX-License-Identifier: MIT
#include "drafts.hpp"
using namespace st;
int main(){return command([]{
    auto more=drafts::published_depth();
    size_t counted=0;
    for(const auto& item:more){
        auto data=json(root()/"experiments/verified-drafts/depth"/(item.id+".json"));
        auto& p=item.at("all");
        counted+=p.n;
        require(item.at("AB").n==7&&p.n==(item.id=="dense"?14:7)&&
                p.base.tokens==p.patch.tokens,"separate depth suite");
        auto& sample=data["runs"][0]["samples"][1];
        auto saved=sample;
        sample["request"]=Text(64,'0');
        rejects([&]{drafts::verify_depth(data);});
        sample=saved;
        sample["patch"]["reason"]=Text(64,'0');
        rejects([&]{drafts::verify_depth(data);});
        sample=saved;
        sample["base"]["cached"]=1;
        rejects([&]{drafts::verify_depth(data);});
        sample=saved;
        data["runs"][0]["samples"].erase(0);
        rejects([&]{drafts::verify_depth(data);});
    }
    require(more.size()==8&&counted==63,"depth coverage");
    auto all=drafts::published();
    for(const auto& item:all){
        auto path=root()/"experiments/verified-drafts/results"/(item.id+".json");
        auto data=json(path);
        auto& summary=item.at("all");
        require(summary.n==56 && item.at("AB").n==28 && item.at("BA").n==28 &&
                summary.ok==item.at("passed").n,"paired coverage");
        size_t rows=0;
        for(auto name:{"open","data","tools","checks","long"})rows+=item.at(name).n;
        require(rows==summary.n && item.at("long").n==4 && item.at("data").n==14 &&
                item.at("open").n==16 && item.at("tools").n==12,"draft categories");
        require(summary.base.tokens==summary.patch.tokens,"token counts");
        auto& cases=data.at("runs");
        cases[1]["order"]="AB";
        rejects([&]{drafts::verify(data);});
        cases[1]["order"]="BA";
        auto& sample=cases[0]["samples"][0];
        auto copy=sample;
        for(auto key:{"request","group","task"}){
            sample[key]="modified";rejects([&]{drafts::verify(data);});sample=copy;
        }
        for(auto key:{"sha256","finish","reason","reason_chars","calls","tokens","ok","first",
                      "cached","seconds","decode_ms","prefill_ms"}){
            auto& field=sample["patch"][key];
            if(field.is_string())field=key==View("finish")?(field=="stop"?"length":"stop"):Text(64,'f');
            else if(field.is_boolean())field=!field.get<bool>();
            else if(one_of(key,{"tokens","calls","reason_chars","cached"}))field=count(field)+1;
            else field=-1.0;
            require(field!=copy.at("patch").at(key),"mutation was a no-op");
            rejects([&]{drafts::verify(data);});
            sample=copy;
        }
        cases[0]["samples"].erase(1);
        rejects([&]{drafts::verify(data);});
    }
    for(bool ru:{false,true}){
        auto doc=drafts::table(all,ru);
        for(auto& row:all)require(doc.find(row.model)!=Text::npos,"missing table entry");
        for(bool narrow:{false,true}){
            const auto matrix=drafts::by_task(all,ru,narrow);
            require(matrix.starts_with("<svg") && matrix.ends_with("</svg>\n") &&
                    matrix.find(ru?"Экономия":"Time saved")!=Text::npos,"missing task matrix");
            if(!ru)require(matrix.find("Data &amp; edits")!=Text::npos &&
                           matrix.find("Text &amp; code")!=Text::npos &&
                           matrix.find(" & ")==Text::npos,"unescaped SVG label");
            const auto body=drafts::chart(all,ru,narrow);
            require(body.starts_with("<svg") && body.find(all.front().model)!=Text::npos &&
                    body.ends_with("</svg>\n"),"incomplete draft image");
        }
    }
});}
