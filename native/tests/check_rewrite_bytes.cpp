// SPDX-License-Identifier: MIT
// Byte-level coverage on generated source. This test assumes an exact
// cursor supplied by the caller. It cannot predict GPU throughput.
#include "../../experiments/repeated-edits/rewrite.hpp"
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <stdexcept>
using namespace strix_rewrite;
using text=std::string;
using row=std::vector<token>;
struct record {
    text before,after;
    std::vector<std::pair<size,size>> positions;
    void copy(const text& s){
        for(char c:s){
            positions.emplace_back(before.size(),after.size());
            before+=c;
            after+=c;
        }
    }
    void map(const text& old_value,const text& new_value){
        positions.emplace_back(before.size(),after.size());
        before+=old_value;after+=new_value;
    }
};
record scenario(unsigned family,unsigned seed){
    std::mt19937 rng(seed);
    record s;
    for(unsigned i=0;i<32;++i){
        const text id=std::to_string(rng()%90000+10000);
        const text v=std::to_string(rng()%47);
        const bool keep=(i%7==3);
        if(family==0){
            s.copy("auto t"+id+" = "+(keep?"x":"w")+".");
            if(keep)s.copy("read");else s.map("read","load");
            s.copy("(\""+id+"\", "+v+");\n");
        }else if(family==1){
            s.copy("assert_eq!(view["+v+"].");
            s.map("code","status");
            s.copy(", Some("+id+"));\n");
        }else if(family==2){
            s.copy("const v"+id+" = await bus.");
            s.map("run","exec");
            s.copy("(p"+v+", ");
            s.map("false","true");
            s.copy(");\n");
        }else if(family==3){
            s.copy("{\"device\": "+id+", \"kind\": \"");
            s.map("x8","x16");
            s.copy("\", \"position\": "+v+"},\n");
        }else if(family==4){
            s.copy("const object_"+id+" = get("+v+").");
            s.map("beta.","");
            s.copy("execute();\n");
        }else if(family==5){
            s.copy("    fetch_"+id+"(");
            s.map("","ctx, ");
            s.copy("p"+v+", flags);\n");
        }else if(family==6){
            s.copy("typealias Item"+id+" = Store<");
            s.map("Legacy","Live");
            s.copy("Model"+v+">\n");
        }else if(family==7){
            s.copy("    lib.activate(\"счётчик/"+id+"\", ");
            s.map("11","25");
            s.copy(", "+v+")\n");
        }else{
            s.copy("    // "+std::to_string(rng())+" "+v+"\n");
            s.copy("    define_"+id+"(session, "+v+");\n");
        }
    }
    return s;
}
int main(){
    for(unsigned family=0;family<9;++family){
        size checked=0,n=0,exact=0,offered=0,accepted=0,plain=0,worse=0;
        for(unsigned j=0;j<20;++j){
            record s=scenario(family,55607+379*j);
            row h(s.before.begin(),s.before.end()),z(s.after.begin(),s.after.end());
            for(auto& c:h)c=static_cast<unsigned char>(c);
            for(auto& c:z)c=static_cast<unsigned char>(c);
            const auto b=h.size();
            h.insert(h.end(),z.begin(),z.end());
            for(auto [at,q]:s.positions){
                if(!q||q+15>z.size()||at+15>b)continue;
                auto p=propose(span(h).first(b+q-1),z[q-1],b,at,15);
                ++checked;
                if(!p.n)continue;
                const auto prefix=[&](auto it,size count){
                    auto m=std::mismatch(it,it+count,z.begin()+q);
                    return static_cast<size>(m.first-it);
                };
                const auto have=prefix(p.ids.begin(),p.n);
                const auto old=prefix(h.begin()+at,15);
                ++n;exact+=have==p.n;worse+=have<old;offered+=p.n;accepted+=have;plain+=old;
            }
        }
        std::cout<<family<<" positions "<<checked<<" proposals "<<n<<" exact "<<exact
                 <<" prefix "<<plain<<" -> "<<accepted<<"/"<<offered<<" worse "<<worse<<'\n';
        if((family==8&&(n||offered))||accepted<plain)throw std::runtime_error("wrong matching direction");
    }
}
