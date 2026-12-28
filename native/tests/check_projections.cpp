// SPDX-License-Identifier: MIT
#include "projections.hpp"
#include "paired_times.hpp"
using namespace st;
namespace {
using ShapeKey=std::array<u64,4>;
// The expert experiment times four routing patterns. Two additional
// patterns that drop slots are used only for the bit comparison.
std::set<ShapeKey> shapes(bool moe) {
    std::set<ShapeKey> wanted;
    if(moe) {
        for(u64 f:{18,16,22,17,21,39}) for(u64 g:{0,1}) {
            if(g && (f==21||f==39)) continue;
            if(!g && (f==22||f==17)) continue;
            for(u64 n=2;n<=6;++n) for(u64 p=0;p<4;++p) wanted.insert({f,g,n,p});
        }
    } else {
        for(u64 n=1;n<=6;++n) {
            wanted.insert({4096,4096,n,0});
            wanted.insert({2560,8192,n,0});
            wanted.insert({16384,1280,n,0});
        }
    }
    return wanted;
}
u64 check_kernel_group(const Json& group,bool moe) {
    const auto& profiles=group.at("profiles");
    const Words fields=moe ?
        Words{"type","gate","width","pattern","base","x4","x8","x16","x1","m4",
              "m8","m16","h4","h8","x6","h6","m6"} :
        Words{"rows","columns","width","base","adj","lin","pad","tile","raw2",
              "lin2","tile2","adj128","lin128","tile128"};
    require(group.size()==2 && group.at("fields").is_array() &&
            group.at("fields").get<Words>()==fields &&
            profiles.is_array() && profiles.size()==(moe?4:6),"invalid timing header");
    u64 checked=0;
    for(size_t i=0;i<profiles.size();++i) {
        const auto& p=profiles[i];
        const auto& times=p.at("medians");
        const auto key_size=moe?4u:3u;
        auto wanted=shapes(moe);
        const u64 seed=moe?(i<2?0:91):(i<2?37:i<4?91:107);
        const u64 buffers=moe||i>=4?1:8;
        const u64 words=moe?128286720:4838400*buffers;
        require(p.size()==7 && str(p.at("gpu"))==((i%2)?"B":"A") &&
                count(p.at("seed"))==seed && count(p.at("buffers"))==buffers &&
                count(p.at("passes"))==(moe?7:11) && count(p.at("loops"))==(moe?6:16) &&
                count(p.at("checked"))==words && times.is_array() &&
                times.size()==wanted.size(),"invalid test conditions");
        for(const auto& row:times) {
            require(row.is_array() && row.size()==fields.size(),"wrong row size");
            ShapeKey key{};
            for(size_t j=0;j<key_size;++j) key[j]=count(row[j]);
            require(wanted.erase(key)==1,"unknown or duplicate shape");
            for(size_t j=key_size;j<fields.size();++j) {
                const double us=real(row[j]);
                require(us>0 && us<10000,"invalid kernel time");
            }
        }
        require(wanted.empty(),"missing timing rows");
        checked+=words;
    }
    return checked;
}
u64 check_kernels(const Json& data) {
    require(data.size()==4 && str(data.at("unit"))=="us","wrong timing file");
    return check_kernel_group(data.at("q8"),false)+check_kernel_group(data.at("q6"),false)+
           check_kernel_group(data.at("moe"),true);
}
} // namespace
int main(){return command([]{
    {
        using namespace paired_times;
        Clusters<10> identical{};
        identical.fill({4.,4.});
        const auto tie=analyze(identical);
        require(tie.p==1&&tie.lower==0&&tie.upper==0,"equal durations changed");
        identical[0][0]=0;
        rejects([&]{analyze(identical);});
        Clusters<12> faster{};
        faster.fill({5.,4.});
        const auto effect=analyze(faster);
        require(effect.p==2./4096&&effect.lower==25&&effect.upper==25,"wrong prompt count");
        Clusters<10> mixed{};
        for(size_t i=0;i<10;++i)mixed[i]={i<5?2.:1.,i<5?1.:2.};
        auto opposite=analyze(mixed);
        require(opposite.p==1&&opposite.lower<0&&opposite.upper>0,"incorrect pairing");
        const auto adjusted=holm({.5,.03125,.0625,.03125,.75});
        require(adjusted==std::vector<double>{1,.15625,.1875,.15625,1},"wrong step-down correction");
        require(holm({.125,.125,.25})==std::vector<double>{.375,.375,.375},"non-monotone correction");
        rejects([]{holm({-.001,.5});});
        rejects([]{holm({.3,1.1});});
    }
    const auto dir=root()/"experiments/deepseek-projections";
    const auto data=json(dir/"holdout.json");
    const auto trials=json(dir/"streams.json");
    const auto folder=root()/"experiments/deepseek-overlap";
    const auto more=json(folder/"long.json");
    auto bad_long=[&](auto edit){
        auto x=more;
        edit(x);
        rejects([&]{pages::long_exchanges(x,false);});
    };
    bad_long([](Json& x){x["user"]="extra";});
    bad_long([](Json& x){x["trials"][2]["runs"][0]["mode"]="bad";});
    bad_long([](Json& x){x["trials"][2]["runs"][1]["rows"][0]["digest"]="bad";});
    bad_long([](Json& x){x["trials"][2]["runs"][3]["rows"].erase(1);});
    bad_long([](Json& x){x["trials"][0]["trial"]="other";});
    bad_long([](Json& x){x["trials"][0]["runs"][0]["mode"]="other";});
    bad_long([](Json& x){x["trials"][0]["runs"][2]["reverse"]=false;});
    bad_long([](Json& x){x["trials"][0]["runs"][3]["rows"][1]["task"]="extra";});
    bad_long([](Json& x){x["trials"][0]["runs"][0]["rows"][1]["hostname"]="extra";});
    bad_long([](Json& x){x["trials"][0]["runs"][0]["rows"][0]["input_tokens"]=100;});
    bad_long([](Json& x){x["trials"][0]["runs"][0]["rows"][2]["digest"]=Text(64,'a');});
    bad_long([](Json& x){x["trials"][1]["runs"][2]["rows"][2]["output_tokens"]=1023;});
    bad_long([](Json& x){x["trials"][1]["runs"][3]["rows"][2]["last_s"]=0;});
    bad_long([](Json& x){x["trials"][1]["runs"][0]["rows"].erase(1);});
    bad_long([](Json& x){x["trials"][1]["runs"].erase(0);});
    bad_long([](Json& x){x["trials"].erase(0);});
    for(bool ru:{false,true}){
        const auto tables=pages::long_exchanges(more,ru);
        require(tables.first.find("/24")!=Text::npos && tables.second.find("/24")!=Text::npos &&
                tables.extension.find("/24")!=Text::npos,
                "missing long comparison");
        const auto page=read_file(folder/(ru?"README.ru.md":"README.md"));
        require(page.find(tables.first)!=Text::npos && page.find(tables.second)!=Text::npos &&
                page.find(tables.extension)!=Text::npos,"stale long tables");
    }
    const auto exchange=json(folder/"streams.json");
    auto invalid=[&](auto edit){
        auto t=exchange;
        edit(t);
        rejects([&]{pages::exchange_trials(t,false);});
    };
    invalid([](Json& t){t["hostname"]="unexpected";});
    invalid([](Json& t){t["context"]=32768;});
    invalid([](Json& t){t["trials"][0]["runs"][0]["mode"]=1;});
    invalid([](Json& t){t["trials"][0]["order"]="reverse";});
    invalid([](Json& t){t["trials"][0]["runs"][0]["rows"][1][0]="en_shop";});
    invalid([](Json& t){t["trials"][0]["runs"][1]["rows"][1][1]=1;});
    invalid([](Json& t){t["trials"][0]["runs"][1]["rows"][0][2]=319;});
    invalid([](Json& t){t["trials"][0]["runs"][1]["rows"][1][3]=0;});
    invalid([](Json& t){t["trials"][0]["runs"][1]["rows"][1][4]=0;});
    invalid([](Json& t){t["trials"][0]["runs"][1]["rows"][1][5]=Text(64,'a');});
    invalid([](Json& t){t["trials"][0]["runs"][0]["rows"][1].push_back("body");});
    invalid([](Json& t){t["trials"][0]["runs"][0]["rows"].erase(1);});
    invalid([](Json& t){t["trials"][0]["runs"].erase(0);});
    invalid([](Json& t){t["trials"].erase(0);});
    for(bool ru:{false,true}) {
        const auto summary=pages::exchange_trials(exchange,ru);
        for(auto key:{"mid","combined"}) {
            const auto& text=summary.tables.at(key);
            require(text.find(ru?"по Холму":"Holm p")!=Text::npos&&text.find("</details>")!=Text::npos,
                    "missing sensitivity check");
        }
        require(summary.answers==890 && summary.tables.size()==9 && summary.chart.find("DeepSeek")!=Text::npos,"wrong exchange trial count");
        const auto published=read_file(folder/(ru?"README.ru.md":"README.md"));
        const auto stem=ru?"ds-ahead-ru":"ds-ahead";
        require(published.find("assets/"+Text(stem)+"-v"+sha256(summary.chart).substr(0,12)+".svg")!=Text::npos,
                "outdated read-ahead chart");
        for(const auto& item:summary.tables)
            require(published.find(item.second)!=Text::npos,"outdated exchange table");
    }
    auto change=[&](auto edit){
        auto t=trials;
        edit(t["batches"]);
        rejects([&]{pages::projection_trials(t,false);});
    };
    change([](Json& b){b[0]["runs"][2]["width"]=0;});
    change([](Json& b){b[2]["runs"][4]["experts"]=0;});
    change([](Json& b){b[1]["runs"][0]["dense"]=2;});
    change([](Json& b){b[1]["reverse"]=false;});
    change([](Json& b){b[0]["runs"][4]["rows"][1][5]=Text(64,'a');});
    change([](Json& b){b[0]["runs"][2]["rows"][3][1]=1;});
    change([](Json& b){b[2]["runs"][6]["rows"][0][4]=0;});
    change([](Json& b){b[2]["runs"][7]["rows"][0][2]=319;});
    change([](Json& b){b[1]["runs"][4]["rows"][0][0]="en_sky";});
    change([](Json& b){b[2]["runs"][7]["rows"][8].push_back("extra");});
    change([](Json& b){b[1]["runs"][2]["rows"].erase(1);});
    change([](Json& b){b[2]["runs"].erase(2);});
    const auto micro=json(dir/"kernels.json");
    require(check_kernels(micro)==842158080,"incomplete kernel sweep");
    auto corrupt=[&](auto edit){
        auto t=micro;
        edit(t);
        rejects([&]{check_kernels(t);});
    };
    corrupt([](Json& t){t["q6"]["profiles"][0]["gpu"]="B";});
    corrupt([](Json& t){t["moe"]["profiles"][1]["seed"]=17;});
    corrupt([](Json& t){t["q8"]["profiles"][0]["checked"]=0;});
    corrupt([](Json& t){t["moe"]["profiles"][1]["medians"][2][8]=0;});
    corrupt([](Json& t){t["q6"]["profiles"][2]["fields"]="private";});
    corrupt([](Json& t){auto& a=t["moe"]["profiles"][0]["medians"];a[0]=a[1];});
    corrupt([](Json& t){t["q8"]["profiles"][0]["medians"].erase(1);});
    for(bool ru:{false,true}) {
        auto r=pages::projections(data,ru);
        require(r.answers==48,"expected 48 streams");
        const auto text=read_file(dir/(ru?"README.ru.md":"README.md"));
        const auto tables=pages::projection_trials(trials,ru);
        require(tables.answers==220 &&
                text.find(tables.repeat)!=Text::npos && text.find(tables.sweep)!=Text::npos,
                "stale projection table");
        require(tables.sweep.find(ru?"43,55":"43.55")!=Text::npos &&
                tables.sweep.find(ru?"-1,74%":"-1.74%")!=Text::npos &&
                tables.repeat.find("/20")!=Text::npos,"short trial counts or rates changed");
        const auto stem=ru?"ds-holdout-ru":"ds-holdout";
        const auto file=pages::current_asset(text,stem);
        require(text.find(r.comparison)!=Text::npos,"outdated holdout table");
        require(pages::fingerprint(stem,r.chart)==file && read_file(root()/file)==r.chart,"stale chart");
        require(r.comparison.find(ru?"45,72":"45.72")!=Text::npos &&
                r.comparison.find(ru?"36,29":"36.29")!=Text::npos &&
                r.comparison.find("20/24")!=Text::npos,"wrong timing aggregates");
        require(r.chart.find(ru?"Все задания":"All prompts")!=Text::npos,"wrong chart language");
    }
    auto bad=[&](auto edit){
        auto t=data;
        edit(t);
        rejects([&]{pages::projections(t,false);});
    };
    bad([](Json& t){t["tasks"][0]["kind"]="prose";});
    bad([](Json& t){t["tasks"][1]["input"]=t["tasks"][2]["input"];});
    bad([](Json& t){t["runs"][1]["mode"]="default";});
    bad([](Json& t){t["runs"][3]["reverse"]=false;});
    bad([](Json& t){t["runs"][2]["rows"][1]["output_tokens"]=97;});
    bad([](Json& t){t["runs"][3]["rows"][0]["input_tokens"]=1;});
    bad([](Json& t){t["runs"][0]["rows"][0]["first_s"]=0;});
    bad([](Json& t){t["runs"][0]["rows"][0]["last_s"]=0;});
    bad([](Json& t){t["runs"][0]["rows"][0]["raw"]="unexpected";});
    bad([](Json& t){t["runs"][2]["rows"][0]["digest"]=Text(64,'0');});
    bad([](Json& t){t["runs"][0]["rows"].erase(1);});
    bad([](Json& t){t["runs"].erase(0);});
});}
