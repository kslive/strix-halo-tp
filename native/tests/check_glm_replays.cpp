// SPDX-License-Identifier: MIT
#include "../../experiments/verified-drafts/requests.hpp"
#include <array>

namespace {
struct Summary {
    u64 reverse=0, plain=0, reason=0, micros=0;
    std::set<Text> misses;
};
void hash_value(const Json &v){
    Text s=str(v);
    require(s.size()==64&&s.find_first_not_of("0123456789abcdef")==Text::npos,"bad fingerprint");
}
// Request serialization is ordered. Configuration fields are keyed scalars
// and may be emitted in a different order by the two report writers.
bool same_settings(const Json& actual,const Json& expected){
    if(!actual.is_object()||!expected.is_object()||actual.size()!=expected.size())return false;
    for(const auto& [key,value]:expected.items()){
        if(!value.is_primitive()||!actual.contains(key))return false;
        const auto& entry=actual.at(key);
        if(entry.type()!=value.type()||entry!=value)return false;
    }
    return true;
}
void validate(const Json& runs,const Text& sequence,const std::array<Json,2>& api,bool check_pages){
    require(runs.is_array() && runs.size()==2,"expected two replay sequences");
    require(api[0].at("settings").at("upload")=="original" &&
            api[1].at("settings").at("upload")=="paired","mismatched preset order");
    Words plan;
    std::istringstream stream(sequence);
    for(Text name;stream>>name;)plan.push_back(name);
    require(plan.size()==37&&plan[0]=="warm","invalid replay plan");
    Words expected{"warm"};
    for(int k=24;k>=1;--k)expected.push_back(Text("think_spot_")+(k<10?"0":"")+std::to_string(k));
    for(auto key:{"spot_12","think_spot_12","think_spot_12","spot_12","think_spot_12","think_spot_11",
                  "think_spot_12","think_spot_13","spot_12","think_spot_12","think_spot_12","spot_12"}){
        expected.emplace_back(key);
    }
    require(plan==expected,"incorrect prompt order");
    Suite suite;
    std::array<Summary,2> counts;
    std::map<std::pair<Text,Text>,bool> checks;
    for(size_t mode=0;mode<runs.size();++mode){
        auto& m=counts[mode];
        const auto& group=runs.at(mode);
        const auto& original=api[mode];
        const auto& pool=original.at("sets").at("quality");
        require(group.is_object()&&group.size()==2&&same_settings(group.at("settings"),original.at("settings")),
                "replay configuration differs");
        const auto& rows=group.at("rows");
        require(rows.is_array()&&rows.size()==36,"incomplete replay");
        for(size_t i=0;i<rows.size();++i){
            const auto& record=rows[i];
            require(record.is_array()&&record.size()==10&&record[0]==plan[1+i],"unexpected record");
            const Text key=plan[i+1];
            const auto body=fixed_task(suite,"glm54-pair","glm",key,78).spec.at("body");
            require(body.at("temperature")==0&&record[4]==sha256(body.dump()),"request mismatch");
            const auto pos=static_cast<size_t>(std::stoi(key.substr(key.size()-2)))-1+
                           (key.starts_with("think_")?24u:0u);
            const auto& r=pool.at("rows").at(pos);
            const auto request=str(record[4]);
            require(r.at(0)==key&&record[1]==r.at(1)&&pool.at("requests").at(pos)==request,
                    "replay differs from original request");
            require(count(record[1])>0&&count(record[2])>0&&count(record[2])<=count(body.at("max_tokens"))&&
                    count(record[3])==0&&pool.at("cached").at(pos)==0,"tokens or cache mismatch");
            for(size_t j=4;j<=6;++j)hash_value(record[j]);
            require(record[7].is_boolean()&&(record[8]=="stop"||record[8]=="length")&&
                    count(record[9])>0&&count(record[9])<600000000,"invalid measurements");
            const bool pass=record[7].get<bool>();
            for(const auto& item:{std::pair{str(r[6]),r[7].get<bool>()},std::pair{str(record[5]),pass}}){
                const auto entry=checks.emplace(std::pair{request,item.first},item.second);
                require(entry.first->second==item.second,"same answer graded differently");
            }
            if(i<24){
                m.reverse+=pass;
                if(!pass)m.misses.insert(key);
            }
            m.plain+=pass&&key=="spot_12";
            m.reason+=pass&&key=="think_spot_12";
            m.micros+=count(record[9]);
        }
        if(check_pages)for(bool ru:{false,true}){
            const auto doc=read_file(root()/"experiments/paired-upload"/(ru?"README.ru.md":"README.md"));
            Text seconds=fixed(m.micros/1e6,2);
            if(ru)std::replace(seconds.begin(),seconds.end(),'.',',');
            std::ostringstream line;
            line<<"| "<<str(group.at("settings").at("upload"))<<" | "<<m.reverse<<"/24 | "
                <<m.plain<<"/4 | "<<m.reason<<"/7 | "<<seconds<<" |";
            require(doc.find(line.str())!=Text::npos && doc.find("draft-probe 8080 glm54-pair glm 78")!=Text::npos,
                    "incorrect repeat summary");
        }
    }
    if(check_pages)require(counts[0].misses==counts[1].misses&&counts[0].misses.size()==2,
                           "different failures, update both reports");
}
}
int main(){
    return command([]{
        const auto series=root()/"experiments/paired-upload";
        const auto data=json(series/"replay.json");
        const auto order=read_file(series/"replay.txt");
        const std::array<Json,2> api{json(series/"reference.json"),json(root()/"models/glm54-pair/measurements.json")};
        validate(data,order,api,true);
        auto reordered=data;
        for(auto& row:reordered){
            auto& settings=row.at("settings");
            const auto draft=settings.at("draft");
            settings.erase("draft");
            settings["draft"]=draft;
        }
        validate(reordered,order,api,false);
        unsigned rejected=0;
        for(unsigned mode=0;mode<2;++mode)for(unsigned j=0;j<23;++j){
            auto run=data;
            auto sequence=order;
            auto& g=run[mode];auto& r=g["rows"][0];
            switch(j){
                case 0:r[0]="wrong";break;
                case 1:r[1]=0;break;
                case 2:r[2]=0;break;
                case 3:r[2]=1<<20;break;
                case 4:r[3]=1;break;
                case 5:r[4]=sha256("wrong");break;
                case 6:r[5]=Text(64,'x');break;
                case 7:r[6]=Text(63,'e');break;
                case 8:r[7]=0;break;
                case 9:r[8]="bad";break;
                case 10:r[9]=0;break;
                case 11:r[9]=600000001;break;
                case 12:r.push_back(1);break;
                case 13:g["settings"]["draft"]=uint64_t{13};break;
                case 14:g["rows"].erase(3);break;
                case 15:g["extra"]=true;break;
                case 16:sequence+=" extra";break;
                case 17:sequence="";break;
                case 18:run.erase(mode);break;
                case 20:g["settings"].erase("draft");break;
                case 21:g["settings"]["unmeasured"]=0;break;
                case 22:g["settings"]["draft"]=g["settings"]["draft"].get<double>();break;
                case 19:{
                    auto& target=g["rows"][26];
                    target[5]=g["rows"][25][5];
                    target[7]=!g["rows"][25][7].get<bool>();
                    break;
                }
            }
            bool failed=false;
            try{validate(run,sequence,api,false);}catch(const std::exception&){failed=true;}
            require(failed,"invalid replay accepted");++rejected;
        }
        std::cout<<"checked 72 replay rows, both summaries and "<<rejected<<" invalid comparisons\n";
    });
}
