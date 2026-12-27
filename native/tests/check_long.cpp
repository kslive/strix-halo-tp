#include "bench.hpp"
#include "launch.hpp"
using namespace st;
int main(){return command([]{
    Suite suite;
    auto reference=suite.plan("trial","qwen","speed",0);
    require(reference.size()==21,"speed size");
    for(bool reverse:{false,true}){
        auto rows=suite.plan("trial","qwen",reverse?"long-reverse":"long-forward",0);
        require(rows.size()==11&&rows[0]==reference[0],"warm-up changed");
        for(size_t i=1;i<=10;++i){
            auto spec=reference[i+(reverse?10:0)];
            spec.at("body").at("max_tokens")=2048;
            require(rows[i]==spec,"request changed");
        }
    }
    rejects([&]{suite.plan("trial","glm","long-forward",0);});
    rejects([&]{suite.plan("trial","qwen","long-reverse",64);});
    std::vector<Json> answers(10,{{"first",0.125},{"last",2.125},{"visible",0.125},{"tokens",101},
                               {"finish","stop"},{"chars",103},{"reason_chars",0},{"limit",2048}});
    answers[1].update({{"tokens",2048},{"finish","length"},{"last",8.125}});
    auto stats=long_summary(answers);
    require(count(stats.at("tokens"))==2957&&real(stats.at("pooled"))==2947./26.,"weight by total time");
    auto bad=answers;
    bad.front()["finish"]="length";
    rejects([&]{long_summary(bad);});
    bad=answers;bad.back()["reason_chars"]=3;
    rejects([&]{long_summary(bad);});
    bad=answers;bad.back()["last"]=0.125;
    rejects([&]{long_summary(bad);});
    for(auto rank:{"rank0","rank1"}){
        Words base={Text(uncensored),rank,"--root","/weights","--rail","mock0"};
        require(Launch(base).engine=="gufo","changed default");
        for(auto mode:{"0","4","5"}){
            auto args=base;
            args.insert(args.end(),{"--experimental-cover",mode});
            if(View(mode)=="5"){rejects([&]{Launch check(args);});continue;}
            Launch trial(args);
            require(trial.engine=="gufo-rx4"&&trial.binary.parent_path().filename()=="gufo-rx4"&&
                    trial.vars.at("STRIX_TP_COVER")==mode&&trial.preview().find("19561")!=Text::npos,
                    "expected an isolated RX4 trial");
        }
    }
});}
