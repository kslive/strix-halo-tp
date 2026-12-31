// SPDX-License-Identifier: MIT
#include "../../experiments/repeated-edits/rewrite.hpp"
#include <iostream>
#include <random>
#include <vector>
#include <stdexcept>
using namespace strix_rewrite;
using row=std::vector<token>;
struct score { size expected=0, issued=0, good=0, wrong=0, left=0, needless=0, proposed=0, prefix=0; };
int main(int argc,char** argv){
    const bool check=argc==2&&std::string(argv[1])=="--check";
    unsigned mistakes=0;
    for(token mode=0;mode<6;++mode){
        score totals;
        for(unsigned seed=0;seed<256;++seed){
            std::mt19937 rng(seed*21317U+4179U);
            row a,b;
            auto same=[&](std::initializer_list<token> z){for(token t:z){a.push_back(t);b.push_back(t);}};
            // Conceptual token IDs. Rewrite a method in a call, keep method
            // references, calls on other receivers and literals unchanged.
            for(token i=0;i<16;++i){
                const bool keep=i%3==2;
                const token label=10000+static_cast<token>(rng()%50000);
                same({29,label,30,31,32,33,34,35});
                switch(mode){
                    case 0:same({40,41,keep?43:42});break;      // different adjacent token
                    case 1:same({40,keep?41:42,43});break;      // receiver before dot
                    case 2:same({keep?45:44,42,43});break;      // extra indirection
                    case 3:case 4:case 5:same({40,42,43});break;
                }
                const auto p=a.size(),q=b.size();
                if(mode==5)same({651,652});
                else same({651});
                if(!keep){
                    b.resize(q);
                    b.push_back(721);
                    if(mode%2==0)b.push_back(722);
                }
                same({51,keep&&mode==3?74:54,keep&&mode==4?77:56,58,2000+i,61,62,63,64,65,66,67,68,69,70,71,72,73});
                if(i<4)continue;
                row ids=a;
                ids.insert(ids.end(),b.begin(),b.begin()+q-1);
                const auto pred=propose(ids,b[q-1],a.size(),p,15);
                if(!keep)++totals.expected;else ++totals.left;
                if(!pred.n)continue;
                ++totals.issued;
                if(keep)++totals.needless;
                auto m=std::mismatch(pred.ids.begin(),pred.ids.begin()+pred.n,b.begin()+q,b.end());
                totals.prefix+=size(m.first-pred.ids.begin());
                totals.proposed+=pred.n;
                if(m.first==pred.ids.begin()+pred.n)++totals.good;
                else ++totals.wrong;
            }
        }
        std::cout<<mode<<" edits "<<totals.expected<<" keep "<<totals.left
                 <<" hit "<<totals.good<<" incorrect "<<totals.wrong<<" on unchanged "<<totals.needless
                 <<" prefix "<<totals.prefix<<'/'<<totals.proposed<<'\n';
        if(totals.wrong||totals.needless||(mode<5&&totals.good!=totals.expected))++mistakes;
    }
    return check&&mistakes?1:0;
}
