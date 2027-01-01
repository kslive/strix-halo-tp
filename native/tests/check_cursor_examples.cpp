// SPDX-License-Identifier: MIT
// Test the cursor and rewrite rules together on generated source.
// Bytes approximate tokens here. This test cannot predict GPU speed.
#include "../../experiments/edit-cursor/deepseek/cursor.hpp"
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
// Check the exact compiled header on generated inputs. A conflicting copy
// can only be displaced by a separately replayed forecast.
void check_advance(){
    auto demand=[](bool pass){if(!pass)throw std::runtime_error("invalid edit extension");};
    size direct=0,from_earlier=0,overlap=0,alternate=0,refused=0;
    for(unsigned family=0;family<9;++family)for(unsigned j=0;j<7;++j){
        auto s=scenario(family,78683+907*j);
        row h(s.before.begin(),s.before.end()),out(s.after.begin(),s.after.end());
        for(auto& c:h)c=static_cast<unsigned char>(c);
        for(auto& c:out)c=static_cast<unsigned char>(c);
        const size boundary=h.size();
        for(size i=0;i<out.size();++i){
            const auto view=span(h);
            const auto id=out[i];
            const auto a=joined::linked(view,id,boundary,15);
            const auto b=joined::advance(view,id,boundary,15,{});
            demand(!joined::advance(view,id,boundary,5,{}).n);
            demand(!joined::advance(view,id,h.size()+1,15,{}).n);
            demand(!joined::advance(view,-1,boundary,15,{}).n);
            if(a.n){
                demand(a.n==b.n && a.ids==b.ids);
                ++direct;
            }else if(b.n){
                bool found=false;
                for(size shift=1;shift<=6 && i>=shift;++shift){
                    const auto prev=joined::linked(view.first(h.size()-shift),out[i-shift],boundary,15+shift);
                    if(prev.first>=shift||prev.n!=shift+b.n)continue;
                    if(!std::equal(prev.ids.begin(),prev.ids.begin()+shift,out.begin()+i-shift+1))continue;
                    if(std::equal(prev.ids.begin()+shift,prev.ids.begin()+prev.n,b.ids.begin()))found=true;
                }
                demand(found);
                ++from_earlier;
            }
            if(b.n && i%5==1){
                demand(b.n<=15 && b.n>=6);
                auto prior=span(b.ids).first(b.n);
                demand(!joined::advance(view,id,boundary,15,prior).n);
                const auto keep=1+i%(b.n-1);
                const auto ext=joined::advance(view,id,boundary,15,prior.first(keep));
                demand(b.ids==ext.ids && b.n==ext.n && ext.first==keep);
                auto changed=b.ids;
                ++changed[keep-1];
                const auto check=joined::advance(view,id,boundary,15,span(changed).first(keep));
                constexpr size lag=16;
                bool expected=false;
                if(i>=lag){
                    const auto prev=joined::linked(view.first(h.size()-lag),out[i-lag],boundary,b.n+lag);
                    expected=prev.n>=lag+keep &&
                        std::equal(prev.ids.begin(),prev.ids.begin()+lag,out.begin()+i-lag+1) &&
                        std::equal(prev.ids.begin()+lag,prev.ids.begin()+prev.n,b.ids.begin());
                }
                demand(bool(check.n)==expected);
                if(expected){
                    demand(check.ids==b.ids && check.first==keep-1 && check.n==b.n);
                    ++alternate;
                }else ++refused;
                ++overlap;
            }
            h.push_back(id);
        }
    }
    demand(alternate>0 && refused>0);
    std::cout<<alternate<<" corroborated and "<<refused<<" refused disagreements\n";
    demand(direct>0 && from_earlier>0 && overlap>0);
    std::cout<<direct<<" direct, "<<from_earlier<<" resumed and "<<overlap<<" checked extensions\n";
}

int main(){
    check_advance();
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
                auto p=predict(span(h).first(b+q-1),z[q-1],b,15);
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
