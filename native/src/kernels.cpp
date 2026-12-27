// Recompute the published GPU selection decisions without requiring a GPU.
#include "lab.hpp"
namespace st::lab {
namespace {
using Shape=std::array<u64,4>;
using Shapes=std::vector<Shape>;
void shape(const Json& row,const Shape& dims){
    for(size_t j=0;j<4;++j)require(count(row.at(j))==dims[j],"unexpected HIP dimensions");
}
void timings(const Json& rows,const Shapes& dims,bool selector,bool q6){
    length(rows,dims.size());
    for(size_t i=0;i<rows.size();++i){
        auto& row=rows[i];
        length(row,5+(selector?3:(!q6&&dims[i][1]?9:6)));
        shape(row,dims[i]);
        for(size_t j=4;j<row.size();++j){
            double t=real(row[j]);
            require(t>0&&(!q6||t<10000),"invalid kernel time");
        }
    }
}
u64 selected(const Shape& s){
    auto [tokens,gate,width,rows]=s;
    if(gate)return width==2048&&rows==256?5:0;
    if(width==256&&rows==8192)return 4;
    if(tokens==4&&width==2048){
        if(rows==2048||rows==6144)return 6;
        if(rows==4608)return 4;
    }
    return 0;
}
double ratio(const Json& trial,size_t i,size_t mode){
    auto& sample=trial.at(i);
    return gain(real(sample.at(4)),real(sample.at(4+mode)));
}
void selection(const Json& sweep,const Json& selector,const Shapes& shapes,bool q6,std::ostream& out){
    std::vector<double> savings;
    size_t chosen=0;
    out<<(q6?"tokens  buffers":"tokens  gate")<<"  K  rows  mode  component and selector time changes\n";
    for(size_t i=0;i<shapes.size();++i){
        auto& dims=shapes[i];
        size_t mode=q6?(dims[3]==2048||dims[2]==12288?4:3):selected(dims);
        if(!mode)continue;
        ++chosen;
        for(auto n:dims)out<<std::setw(6)<<n;
        out<<std::setw(6)<<mode;
        for(size_t j=0;j<sweep.size();++j){
            auto change=ratio(sweep.at(j),i,mode);
            if(j<2)require(change<(q6?0:-1),"selected mode missed threshold");
            out<<"   "<<f(change)<<"%";
        }
        for(auto& run:selector){
            auto change=ratio(run,i,1);
            out<<"   "<<f(change)<<"%";savings.push_back(-change);
        }
        out<<'\n';
    }
    require(chosen==size_t(q6?32:9),"selection count");
    if(q6){
        auto [lo,hi]=std::minmax_element(savings.begin(),savings.end());
        out<<"Selector savings  min "<<f(*lo)<<"%  median "<<f(median(savings))<<"%  max "<<f(*hi)<<"%\n";
    }
}
void q6_trials(const Json& data,std::ostream& out){
    auto& trace=data.at("trace");length(trace,5);
    u64 calls=0;double ms=0;
    for(auto& row:trace.at(4)){
        calls=add(calls,count(row.at(1)));ms+=real(row.at(3));
    }
    double fraction=real(trace.at(3));
    require(count(trace.at(0))==50000&&calls==count(trace.at(2))&&calls>0&&calls<=50000&&
            fraction>0&&fraction<=100&&std::abs(1e8*ms/real(trace.at(1))-fraction)<.01,"trace totals");
    out<<calls<<" of 50000 calls   "<<f(fraction,3)<<"% of GPU kernel time\n";
    Shapes shapes;
    for(u64 t:{2,3,4,6}){
        shapes.insert(shapes.end(),{{t,1,4096,4096},{t,4,4096,4096},{t,4,4096,2048},{t,4,8192,2048},
                                     {t,4,8192,4096},{t,4,2048,4096},{t,4,4096,6144},{t,1,12288,4096}});
    }
    auto& rejected=data.at("rejected");length(rejected,shapes.size());
    u64 errors=0,values=0;
    for(size_t i=0;i<shapes.size();i++){
        auto& r=rejected[i];shape(r,shapes[i]);
        require(count(r.at(4))==4,"incorrect rejected unroll");
        errors=add(errors,count(r.at(5)));values+=shapes[i][0]*shapes[i][3];
    }
    require(errors==335090,"unexpected unroll mismatch count");
    for(bool selector:{false,true}){
        auto key=selector?"selector":"sweep";
        auto& rounds=data.at(key);length(rounds,selector?1:3);
        for(auto& trial:rounds)timings(trial,shapes,selector,true);
        u64 modes=selector?3:6;
        require(data.at("counts").at(key)==Json::array({modes*shapes.size(),modes*values,0}),"bad Q6 totals");
        out<<key<<"  "<<rounds.size()<<" passes  "<<modes*values<<" comparisons per pass\n";
    }
    selection(data.at("sweep"),data.at("selector"),shapes,true,out);
}
void q8_trials(const Json& data,std::ostream& out){
    Shapes shapes;
    for(u64 t:{2,3,4}){
        shapes.insert(shapes.end(),{{t,0,2048,6144},{t,0,2048,4608},{t,0,2048,2048},
                                     {t,0,256,2048},{t,0,256,8192},{t,1,2048,256}});
    }
    for(bool selector:{false,true}){
        auto key=selector?"selector":"sweep";
        auto& group=data.at(key);auto& rounds=group.at("rounds");length(rounds,2);
        u64 tests=0,values=0;
        auto add_shape=[&](u64 t,u64 r,u64 n){
            if(selector)n=3;
            tests+=n;values+=n*t*r;
        };
        for(auto& s:shapes)add_shape(s[0],s[3],s[1]?9:6);
        for(u64 tokens:{2,3,4})for(u64 rows:{64,72,64,72,256})add_shape(tokens,rows,6);
        require(num(group,"tests")==tests&&num(group,"values")==values&&!num(group,"mismatches"),"bad Q8 totals");
        for(auto& trial:rounds)timings(trial,shapes,selector,false);
        out<<key<<"  "<<tests<<" comparisons per pass  "<<values<<" values  two passes\n";
    }
    selection(data.at("sweep").at("rounds"),data.at("selector").at("rounds"),shapes,false,out);
    auto& profile=data.at("profile");length(profile,15);
    std::set<std::tuple<u64,bool,u64>> seen;
    u64 calls=0;double percent=0;
    for(auto& row:profile){
        length(row,4);length(row.at(0),3);
        u64 t=count(row[0][0]),n=count(row[1]),r=count(row[0][2]);double part=real(row[3]);
        require(t>=2&&t<=4&&n&&r&&seen.emplace(t,row[0][1].get<bool>(),r).second&&
                real(row[2])>0&&part>0&&part<100,"bad profile");
        calls=add(calls,n);percent+=part;
    }
    out<<"Profiled groups   "<<calls<<" calls  "<<f(percent,3)<<"% GPU time\n";
}
}
void kernels(View id,const Json& data,std::ostream& out){
    if(id=="glm-q6")q6_trials(data,out);
    else if(id=="q8-rows")q8_trials(data,out);
    else fail("unknown kernel report");
}
}
