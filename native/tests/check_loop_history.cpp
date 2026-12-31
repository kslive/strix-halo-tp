// SPDX-License-Identifier: MIT
#include "loop_history.hpp"
using namespace st;

int main(){return command([]{
    const auto source=json(root()/"experiments/loop-history/samples.json");
    const auto report=history::summarize(source);
    require(report.size()==3 && report.at("q8_0").size()==12,"formats and rows");
    auto data=source;
    auto bad=[&](){rejects([&]{ history::summarize(data); }); data=source;};
    data.erase(0); bad();
    data[1]=data[0]; bad();
    data[0][1]=2; bad();
    data[0][2]="f32"; bad();
    data[0][3]=65537; bad();
    data[0][4]=257; bad();
    data[0][5]=7; bad();
    data[0][6].erase(1); bad();
    data[0][7][0]=0; bad();
    data[0][7][0]="36.5"; bad();
    data[0][7][0]=std::numeric_limits<double>::quiet_NaN(); bad();
    for(auto& row:data){
        for(int i=0;i<12;++i){
            row[6][i]=30.0;
            row[7][i]=10.0;
        }
    }
    const auto check=[&](){return history::summarize(data).at("q8_0").at(8192);};
    auto p=check();
    require(p.low==3 && p.high==3 && p.both_orders,"median direction");
    auto it=std::find_if(data.begin(),data.end(),[](auto& row){return row[2]=="q8_0" && row[3]==8192;});
    for(int i=0;i<3;++i)(*it)[7][2*i]=70.0;
    require(check().low==3 && !check().both_orders,"losing median in one order");
    (*it)[7][4]=10.0;
    for(int i:{1,3})(*it)[7][i]=70.0;
    require(check().low==3 && !check().both_orders,"four losses out of twelve");
    (*it)[7][1]=10.0;
    require(check().both_orders,"nine wins in both orders combined");
    const auto& q=report.at("q8_0");
    require(!q.at(256).both_orders && q.at(256).high<1 && q.at(768).both_orders,"short cache control");
    require(q.at(8192).low>2.46 && q.at(8192).high<4.17,"published interval");
    for(bool ru:{false,true}){
        auto name=ru?"2,47–4,16×":"2.47–4.16×";
        require(history::table(report,ru).find(name)!=Text::npos,"history chart and table disagree");
        for(bool mobile:{false,true}){
            const auto body=history::chart(report,ru,mobile);
            require(body.find(name)!=Text::npos && body.find("262144")!=Text::npos,"chart values");
        }
    }
});}
