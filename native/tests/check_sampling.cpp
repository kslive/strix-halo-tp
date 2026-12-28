// SPDX-License-Identifier: MIT
#include "sampling.hpp"
using namespace st;
int main(){return command([]{
    const auto dir=root()/"experiments/deepseek-overlap";
    const auto data=json(dir/"requests.json");
    auto invalid=[&](auto edit){
        auto t=data;
        edit(t);
        rejects([&]{pages::sampling(t,false);});
    };
    invalid([](Json& t){t["hostname"]="unexpected";});
    invalid([](Json& t){t["groups"][0]["runs"][1]["checks"][28][2]=1001;});
    invalid([](Json& t){t["edges"][1][10]=Text(64,'d');});
    invalid([](Json& t){t["edges"][65][3]=7;});
    invalid([](Json& t){t["edges"][0][4]=0;});
    invalid([](Json& t){t["edges"][0][1]=42;});
    invalid([](Json& t){t["edges"][0][5]=2;});
    invalid([](Json& t){t["edges"][0][6]=-1;});
    invalid([](Json& t){t["edges"][0][7]=99;});
    invalid([](Json& t){t["edges"][0][8]=0;});
    invalid([](Json& t){t["edges"][0][9]="error";});
    invalid([](Json& t){t["edges"][0].push_back("extra");});
    invalid([](Json& t){t["edge_columns"][0]="name";});
    invalid([](Json& t){t["edges"].erase(0);});
    invalid([](Json& t){t["output_limit"]=321;});
    invalid([](Json& t){t["thinking"]=true;});
    invalid([](Json& t){t["stream_columns"][0]="name";});
    invalid([](Json& t){t["groups"][0]["runs"][0]["seed"]=nullptr;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["temperature"]=nullptr;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["draw"]="position";});
    invalid([](Json& t){t["groups"][0]["runs"][0]["streams"][0][5]="bad";});
    invalid([](Json& t){t["groups"][0]["runs"][0]["streams"][0][1]=100;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["streams"][0][3]=1000;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["streams"][0][2]=1;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["streams"][0].push_back("extra");});
    invalid([](Json& t){t["groups"][0]["runs"][0]["checks"][0][5]=123;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["checks"][3][3]="tool_calls";});
    invalid([](Json& t){t["groups"][0]["runs"][0]["checks"][3][0]="unexpected";});
    invalid([](Json& t){t["groups"][0]["runs"][0]["checks"][3].push_back("unexpected");});
    invalid([](Json& t){t["groups"][0]["runs"][0]["checks"][4][2]=113;});
    invalid([](Json& t){t["groups"][0]["runs"][0]["checks"][0][4]=Text(64,'a');});
    invalid([](Json& t){t["groups"][0]["runs"].erase(0);});
    invalid([](Json& t){t["groups"].erase(0);});
    invalid([](Json& t){t["groups"][7]["runs"][0]["streams"][0][5]=Text(64,'b');});
    invalid([](Json& t){t["groups"][8]["runs"][0]["streams"][9][5]=Text(64,'e');});
    invalid([](Json& t){t["groups"][8]["runs"][1]["streams"][4][5]=Text(64,'c');});
    invalid([](Json& t){t["groups"][8]["runs"][0]["checks"][38][4]=Text(64,'d');});
    invalid([](Json& t){t["groups"].back()["runs"][0]["seed"]=42;});
    invalid([](Json& t){auto& a=t["groups"].back()["runs"][0]["streams"];std::swap(a[0],a[9]);});
    invalid([](Json& t){t["groups"][7]["runs"][5]["streams"][2][5]=Text(64,'b');});
    invalid([](Json& t){t["groups"][8]["runs"][0]["checks"][28][2]=1001;});
    invalid([](Json& t){
        auto& runs=t["groups"][8]["runs"];
        runs[1]["checks"][6]=runs[0]["checks"][6];
        runs[1]["checks"][6][2]=runs[0]["checks"][6][2].get<unsigned>()==1?2:1;
    });
    invalid([](Json& t){t["groups"].back()["runs"][0]["temperature"]=0;});
    invalid([](Json& t){t["groups"].back()["runs"][0]["streams"][0].push_back("source");});
    // Four faster code tasks (8 s), six slower prose tasks (12 s).
    // The control always takes 10 s. Seed order reverses twice.
    auto sample=data;
    for(auto& block:sample["groups"]) {
        if(!block["group"].get<Text>().starts_with("seed-"))continue;
        auto& runs=block["runs"];
        auto& a=runs[0]["streams"];
        auto& b=runs[1]["streams"];
        for(size_t j=0;j<a.size();++j) {
            const auto key=a[j][0].get<Text>();
            const bool prose=key.starts_with("en_") || key.starts_with("ru_");
            a[j][2]=320;
            a[j][3]=1.0;
            a[j][4]=11.0;
            a[j][6]="length";
            b[j]=a[j];
            b[j][4]=prose?13.0:9.0;
        }
    }
    const auto summary=pages::sampling(sample,false).speeds;
    for(const auto* needle:{"31.90 → 30.67","-3.85%","16/40","4/10","40/40","-13.79% to 8.70%"})
        require(summary.find(needle)!=Text::npos,"incorrect task bootstrap");
    for(bool ru:{false,true}){
        const auto report=pages::sampling(data,ru);
        require(report.answers==390 && report.graded==520 && !report.checks.empty() &&
                !report.speeds.empty(),"missing sampling evidence");
        require(report.speeds.ends_with("</details>") && report.speeds.find("/40")!=Text::npos && report.speeds.find("/10")!=Text::npos,
                "missing paired seed report");
        const auto text=read_file(dir/(ru?"SAMPLING.ru.md":"SAMPLING.md"));
        require(text.find(report.speeds)!=Text::npos && text.find(report.checks)!=Text::npos,
                "outdated sampling tables");
    }
});}
