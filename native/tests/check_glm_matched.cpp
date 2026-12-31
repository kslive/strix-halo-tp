// SPDX-License-Identifier: MIT
#include "../../experiments/paired-upload/matched.hpp"
using namespace st;
int main(){
    return command([]{
        const auto src=json(root()/"experiments/paired-upload/reference.json");
        const auto dst=json(root()/"models/glm54-pair/measurements.json");
        const auto stats=upload::matched_api(src,dst);
        for(bool ru:{true,false}){
            const auto body=upload::compare_api_table(stats,ru);
            require(body.find("original")!=Text::npos && body.find("paired")!=Text::npos &&
                    body.find("/52")!=Text::npos && body.find("/72")!=Text::npos,"missing GLM totals");
        }
        for(const auto& mode:stats.modes){
            require(mode.groups.at(0).rates.size()==8 && mode.groups.at(1).rates.size()==8 &&
                    mode.groups.at(2).rates.size()==4,"wrong GLM prompt groups");
        }
        const auto groups=cycle::overview();
        const auto records=edits::study(json(root()/"experiments/verified-edits/edits.json"));
        const auto totals=upload::paired_score(stats,groups);
        for(bool ru:{true,false}){
            const auto body=upload::intro(stats,groups,records,ru);
            require(body.find(std::to_string(totals.after)+"/"+std::to_string(totals.total))!=Text::npos &&
                    body.find("experiments/paired-upload/")!=Text::npos &&
                    body.find("experiments/verified-edits/sampled.patch")!=Text::npos &&
                    body.find(ru?"Новый код":"New code")!=Text::npos,"missing GLM comparison");
        }
        for(const auto& mode:stats.modes)require(mode.full.size()==20,"missing end-to-end rates");
        cycle::Strip ex{};
        ex.model="GLM-5.4 "+stats.quant;
        ex.suite="loopcode";
        ex.exercises.resize(6);
        ex.seconds={1.0,2.0};
        ex.count[0]=4;
        ex.trial[0]=3;
        ex.lost=2;
        const auto ref=upload::paired_score(stats,{});
        const auto tests=upload::paired_score(stats,{ex});
        require(tests.total==58 && tests.before==ref.before+4 && tests.after==ref.after+3 &&
                tests.lost==ref.lost+2 && tests.gained==ref.gained+1,"incorrect turnover");
        for(unsigned j=0;j<10;++j){
            auto v=ex;
            switch(j){
                case 0:v.suite="other";break;
                case 1:v.seconds[1]=0;break;
                case 2:v.lost=5;break;
                case 3:v.lost=0;break;
                case 4:v.trial[0]=6;break;
                case 5:v.exercises.resize(7);break;
                case 6:v.count[0]=7;break;
                case 7:v.seconds[0]=0;break;
                case 8:v.trial[0]=7;break;
                case 9:break;
            }
            bool bad=false;
            try{
                std::vector<cycle::Strip> rows{v};
                if(j==9)rows.push_back(v);
                (void)upload::paired_score(stats,rows);
            }catch(const std::exception&){bad=true;}
            require(bad,"invalid paired GLM grade was accepted");
        }
        auto same=src;
        same["settings"]["upload"]="paired";
        const auto control=upload::matched_api(src,same);
        require(control.faster==0 && control.checked==52 && control.matched==72 && control.thoughts==72 &&
                control.up==0 && control.down==0 && control.cached_changed==0,"identity pair changed");
        {
            auto change=same;
            auto& row=change["sets"]["quality"]["rows"][5];
            const bool pass=row[7].get<bool>();
            row[7]=!pass;
            row[6]=sha256("changed");
            row[8]=7;
            change["sets"]["quality"]["reason"][5]=sha256("private");
            const auto shift=upload::matched_api(src,change);
            require(shift.down==static_cast<u64>(pass) && shift.up==static_cast<u64>(!pass) &&
                    shift.checked==51 && shift.matched==71 && shift.thoughts==71,"missed paired change");
        }
        {
            auto change=same;
            auto& rows=change["sets"]["speed"]["rows"];
            const auto before=control.modes[1].groups[0].repeats;
            const bool exact=rows[0][6]==rows[19][6];
            rows[19][6]=exact?Json(sha256("different repeat")):rows[0][6];
            const auto after=upload::matched_api(src,change);
            require(after.modes[1].groups[0].repeats==(exact?before-1:before+1) &&
                    after.modes[1].groups[1].repeats==control.modes[1].groups[1].repeats &&
                    after.modes[1].groups[2].repeats==control.modes[1].groups[2].repeats,
                    "incorrect per-group mirror count");
            bool rejected=false;
            try{(void)upload::api_group("unlisted");}catch(const std::exception&){rejected=true;}
            require(rejected,"unknown code sample");
        }
        for(unsigned i=0;i<27;++i){
            auto base=src,alt=same;
            auto& a=base["settings"];
            auto& b=alt["settings"];
            auto& q=alt["sets"]["quality"];
            switch(i){
                case 20:a["tiles"]="routed";break;
                case 21:b["tiles"]="invalid";break;
                case 22:a.erase("tiles");break;
                case 23:a["exchange"]="frames";break;
                case 24:b["exchange"]="invalid";break;
                case 25:b["exchange"]="verify";break;
                case 26:b.erase("exchange");break;
                case 0:a["upload"]="serial";break;
                case 1:a["mode"]="range";break;
                case 2:a["draft"]=4;break;
                case 3:a["ubatch"]=256;break;
                case 4:b["upload"]="original";break;
                case 5:b["kv"]=a["kv"]=="q8_0"?"f16":"q8_0";break;
                case 6:b["wire"]=a["wire"]=="default"?"f32":"default";break;
                case 7:b["cache"]=count(a["cache"])==0?1024:0;break;
                case 8:alt["context"]=count(alt["context"])==32768?65536:32768;break;
                case 9:q["requests"][2]=sha256("different");break;
                case 10:q["rows"][3][1]=count(q["rows"][3][1])+1;break;
                case 11:q["rows"][4][7]=!q["rows"][4][7].get<bool>();break;
                case 12:q["cached"][2]=count(q["rows"][2][1])+1;break;
                case 13:base["sets"]["speed"]["rows"][12][2]=319;break;
                case 14:q["reason"].erase(0);break;
                case 15:alt["sets"]["smoke"]["rows"].erase(1);break;
                case 16:a["upload"]="paired";break;
                case 17:b["upload"]="serial";break;
                case 18:a["set"]="other";break;
                case 19:alt["quant"]="trial";break;
            }
            bool failed=false;
            try{(void)upload::matched_api(base,alt);}catch(const std::exception&){failed=true;}
            require(failed,"accepted invalid GLM API pair");
        }
    });
}
