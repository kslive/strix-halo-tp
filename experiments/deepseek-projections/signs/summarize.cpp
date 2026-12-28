// SPDX-License-Identifier: MIT
// Four timing files in device/seed order. Export a numeric schema only.
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
namespace {
using Times=std::array<double,6>;
using Key=std::array<int,4>;
using Samples=std::array<Times,12>;
using Batch=std::map<Key,Samples>;
void need(bool valid) {
    if (!valid) throw std::runtime_error("invalid input");
}
template<class T> void read(std::istream& f,T& v) { need(bool(f>>v)); }
void end_row(std::istream& f) {
    std::string more;
    need(!(f>>more) && f.eof());
}
Batch load(const char* path,bool grid) {
    std::ifstream in(path);
    std::string s;
    need(bool(std::getline(in,s)) && s==(grid?"gfx1151 12 6 base bytes half compact wide reuse":
        "gfx1151 12 6 base lds parity direct both global"));
    Batch rows;
    for(int i=0;i<(grid?480:1200);++i) {
        need(bool(std::getline(in,s)) && s.size()<256);
        std::istringstream row(s);
        std::string tag;
        read(row,tag);
        need(tag=="time");
        Key k{};
        for(auto& q:k) read(row,q);
        const auto [t,g,n,p]=k;
        need((grid?t==18:(t==16 || t==17 || t==18)) && (g==1 || (g==0 && t!=17))
             && n>=2 && n<=6 && p>=0 && p<4);
        int pass{};
        read(row,pass);
        need(pass>=0 && pass<12);
        auto& sample=rows[k][pass];
        need(sample[0]==0);
        for(auto& v:sample) {
            read(row,v);
            need(v>0 && v<1e6 && std::isfinite(v));
        }
        end_row(row);
    }
    need(rows.size()==(grid?40u:100u));
    need(bool(std::getline(in,s)) && s==(grid?"checked 13363200 mismatches 0":"checked 30873600 mismatches 0"));
    need(!std::getline(in,s) && in.eof());
    return rows;
}
Times medians(const Samples& set) {
    Times m{};
    for(size_t col=0;col<m.size();++col) {
        std::array<double,12> x{};
        for(size_t i=0;i<x.size();++i) x[i]=set[i][col];
        std::sort(x.begin(),x.end());
        need(x[0]>0);
        m[col]=(x[5]+x[6])/2;
    }
    return m;
}
struct Summary {
    Times us{};
    std::array<unsigned,6> wins{};
    void add(const Times& m) {
        for(size_t i=0;i<m.size();++i) {
            us[i]+=m[i];
            wins[i]+=(m[i]<m[0]);
        }
    }
};
}
int main(int argc,char** argv) try {
    const bool grid=argc==6 && std::string(argv[1])=="--iq3";
    if (argc!=5 && !grid) {
        std::cerr<<"usage: summarize [--iq3] GPU1_0 GPU1_104729 GPU2_0 GPU2_104729\n";
        return 2;
    }
    const auto files=argv+(grid?2:1);
    const std::array<Batch,4> runs{load(files[0],grid),load(files[1],grid),
                                   load(files[2],grid),load(files[3],grid)};
    std::ostringstream out;
    out<<"gpu,seed,format,gate,tokens,pattern,base_us,"
       <<(grid?"bytes_us,half_us,compact_us,wide_us,reuse_us\n":"lds_us,parity_us,direct_us,both_us,global_us\n")
       <<std::fixed<<std::setprecision(4);
    std::array<Summary,3> stats{};
    for(size_t i=0;i<runs.size();++i) {
        const auto gpu=1+i/2;
        for(const auto& [key,group]:runs[i]) {
            auto m=medians(group);
            stats[0].add(m);
            stats[gpu].add(m);
            out<<gpu<<','<<(i%2?104729:0);
            for(auto k:key) out<<','<<k;
            for(auto x:m) out<<','<<x;
            out<<'\n';
        }
    }
    std::cout<<out.str();
    need(bool(std::cout));
    std::cerr<<std::fixed<<std::setprecision(2);
    for(size_t i=0;i<stats.size();++i) {
        const auto& s=stats[i];
        std::cerr<<(i==0?"Both":i==1?"GPU 1":"GPU 2");
        for(size_t j=1;j<s.us.size();++j)
            std::cerr<<"  "<<100*(s.us[0]/s.us[j]-1)<<"% ("<<s.wins[j]<<")";
        std::cerr<<'\n';
    }
    return 0;
} catch(const std::exception&) {
    std::cerr<<"Expected four complete trials without mismatches.\n";
    return 1;
}
