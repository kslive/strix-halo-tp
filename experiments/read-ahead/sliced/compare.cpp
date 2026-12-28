// SPDX-License-Identifier: MIT
// Compare four rounds per schedule, shape and GPU. No HIP installation needed.
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <map>
#include <vector>

namespace {
void require(bool ok) {
    if (!ok) throw std::runtime_error("invalid, duplicate or incomplete shape measurement");
}
using Rounds=std::array<double,4>;
double middle(Rounds x) {
    std::sort(x.begin(),x.end());
    require(x.front()>0);
    return 0.5*(x[1]+x[2]);
}
} // namespace

int main(int argc,char** argv) try {
    const bool iq=argc==2&&std::string(argv[1])=="iq4";
    require(iq||argc==1);
    using Names=std::vector<std::string>;
    const Names schedules=iq ? Names{"base","r3","r4","w8r2","w8r3","w8r4","w8r4t2",
                                    "r4t2","w8r4s1","w16r4s1","w8r3s1","w16r2"} :
                               Names{"base","t2","r4","r4t2","w8r3","w8r4","w8r4t2",
                                    "w8r2","w12r3","w16r4s1"};
    using Counts=std::vector<int>;
    const Counts batches=iq?Counts{3,5,6,7}:Counts{3,4,5};
    using Key=std::tuple<int,int,int,int,std::string>;
    std::map<Key,Rounds> samples;
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream row(line);
        int it,host,m,k,b,r;
        double us,gb;
        std::string name,extra;
        require(bool(row>>it>>host>>m>>k>>b>>r>>name>>us>>gb) && !(row>>extra));
        require((it==40||it==240) && (host==1||host==2) && r>=0 && r<4);
        require(std::find(batches.begin(),batches.end(),b)!=batches.end());
        require((m==8704&&k==5120)||(m==5120&&k==8704));
        require(std::find(schedules.begin(),schedules.end(),name)!=schedules.end());
        // Both columns have been rounded to three decimal places by the GPU harness.
        const double bytes=m*(k/256)*(iq?136.:176.);
        require(us>0 && gb>0 && std::abs(gb*us-bytes/1000.)<=.00051*(us+gb));
        auto& dst=samples[{it,host,m,b,name}][r];
        require(dst==0);
        dst=us;
    }
    require(std::cin.eof() && samples.size()==2*2*2*batches.size()*schedules.size());
    std::cout<<std::fixed<<std::setprecision(3);
    for (int it:{240,40}) {
        std::cout<<"## "<<it<<" launches per round\n\n"
                 <<"| M | K | Rows | Schedule | GPU 1, µs | GPU 2, µs | GPU 1 gain | GPU 2 gain |\n"
                 <<"| --: | --: | --: | :-- | --: | --: | --: | --: |\n";
        for (int m:{8704,5120}) for (int b:batches) for (const auto& s:schedules) {
            std::cout<<"| "<<m<<" | "<<(m==8704?5120:8704)<<" | "<<b<<" | "<<s;
            auto time=[&](int h,const std::string& v){return middle(samples.at({it,h,m,b,v}));};
            for (int h:{1,2}) std::cout<<" | "<<time(h,s);
            for (int h:{1,2}) std::cout<<" | "<<100*(time(h,"base")/time(h,s)-1)<<"%";
            std::cout<<" |\n";
        }
        if (it==240) std::cout<<"\n";
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
