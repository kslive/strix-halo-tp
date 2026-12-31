// SPDX-License-Identifier: MIT
// Validate two deterministic synthetic GGML attention sweeps. No model or GPU required.
#include "common.hpp"
#include <array>
#include <set>
#include <cmath>

using namespace st;
namespace {
struct Sweep{
    u64 changes=0,hidden=0,live=0,resets=0;
};
Sweep verify(const Json& report,u64 forms,u64 seeds){
    require(report.is_object()&&report.size()==3,"expected shapes and both Vulkan runs");
    const auto& shapes=report.at("shapes");
    require(shapes.is_array()&&shapes.size()==forms,"wrong number of shapes");
    std::set<std::pair<u64,u64>> seen;
    for(const auto& f:shapes){
        require(f.is_array()&&f.size()==2,"bad shape");
        const auto n=count(f.at(0)),m=count(f.at(1));
        require(n&&n<=128&&n<=m&&m<=1024&&seen.emplace(n,m).second,"invalid or duplicate shape");
    }
    const auto& before=report.at("before");const auto& after=report.at("after");
    Text sha=str(before.at("sha256"));
    require(sha.size()==64&&sha.find_first_not_of("0123456789abcdef")==Text::npos&&sha==str(after.at("sha256")),
            "original tensor mismatch");
    std::array<Sweep,2> totals{};
    for(unsigned path=0;path<2;++path){
        const auto& obj=path?after:before;
        const auto& rows=obj.at("rows");
        require(obj.is_object()&&obj.size()==2&&rows.is_array()&&rows.size()==7*seeds*forms,"missing rows");
        auto& out=totals[path];
        size_t it=0;
        for(u64 s=0;s<seeds;++s)for(const auto& f:shapes)for(u64 change:{1u,2u,3u,4u,5u,6u,0u}){
            const auto& row=rows.at(it++);
            require(row.is_array()&&row.size()==10,"bad row size");
            const auto n=count(f.at(0)),m=count(f.at(1));
            const auto cap=((m+255)/256)*256;
            auto at=[&](size_t k){return count(row.at(k));};
            require(at(0)==n&&at(1)==m&&at(2)==cap&&at(3)==s&&at(4)==change,"unexpected trial order");
            const auto bits=at(5),diff=at(6),front=at(7),last=at(8);
            const auto peak=real(row.at(9));
            require(bits<=n*16384&&diff<=bits&&front<=16384&&last<=16384,"bad counters");
            require((n==1?(front==diff&&last==diff):front+last<=diff),"bad boundary counters");
            require(std::isfinite(peak)&&peak>=0&&(peak>0)==(diff>0),"bad numerical delta");
            if(change==0){
                require(!bits,"changed after reset");
                ++out.resets;
            }else if(change==6){
                require(diff>0,"visible change was missed");
                ++out.live;
                if(path)require(before.at("rows").at(it-1)==row,"changed positive control");
            }else{
                if(m==cap||path)require(!bits,"hidden data affected attention");
                out.changes+=bits>0;
                ++out.hidden;
            }
        }
        require(out.hidden==forms*seeds*5&&out.live==forms*seeds&&out.resets==out.live,"bad totals");
    }
    require(totals[0].changes>0&&totals[1].changes==0,"missing negative control");
    return totals[0];
}
void verify_model(const Json& data,const Json& requests){
    require(data.is_object()&&data.size()==2,"missing diagnostic run");
    constexpr std::array<View,4> names{"py_cache","en_sky","ts_queue","ru_rail"};
    constexpr std::array<size_t,4> ids{0,1,2,4};
    const auto& base=data.at("before");
    for(bool patched:{false,true}){
        const auto& rows=data.at(patched?"after":"before");
        require(rows.is_array()&&rows.size()==4,"wrong pair count");
        u64 compared=0;
        for(size_t i=0;i<rows.size();++i){
            const auto& r=rows.at(i);
            require(r.is_object()&&r.size()==10&&str(r.at("task"))==names[i],"wrong task");
            require(r.at("request")==requests.at(ids[i]),"request hash");
            auto prompt=count(r.at("prompt"));
            require(prompt&&prompt<=2048&&prompt==count(base.at(i).at("prompt")),"different prompts");
            auto score=count(r.at("score")),token=count(r.at("token"));
            require(patched?(score==0&&token==0):(score>0&&score<=token&&token<=320),"first difference");
            for(auto k:{"length","cached","compared","diverged","hashes"})
                require(r.at(k).is_array()&&r.at(k).size()==2,"bad pair");
            for(size_t j=0;j<2;++j){
                auto n=count(r.at("compared").at(j)),diff=count(r.at("diverged").at(j));
                require(n==212*64&&diff<=n&&(diff==0)==patched,"wrong number of comparisons");
                compared+=n;
                require(count(r.at("length").at(j))==320&&!count(r.at("cached").at(j)),"length or cache");
                auto hash=str(r.at("hashes").at(j));
                require(hash.size()==64&&hash.find_first_not_of("0123456789abcdef")==Text::npos,"bad output hash");
                if(patched)require(r.at("hashes").at(j)!=base.at(i).at("hashes").at(j),"control expected to differ");
            }
            require((r.at("hashes").at(0)==r.at("hashes").at(1))==patched,"unexpected repeat result");
        }
        require(compared==108544,"comparison count changed");
    }
}
}
int main(){
    return command([]{
        const auto data=json(root()/"experiments/hidden-kv/checks.json");
        require(data.is_array()&&data.size()==2,"expected two independent sweeps");
        u64 changed=0,hidden=0,live=0;
        for(unsigned i=0;i<2;++i){
            const auto& entry=data.at(i);
            const u64 forms=i?32:18,seeds=i?4:2;
            auto t=verify(entry,forms,seeds);
            changed+=t.changes;hidden+=t.hidden;live+=t.live;
            auto bad=entry;
            for(unsigned k=0;k<16;++k){
                auto& rows=bad.at("after").at("rows");
                switch(k){
                    case 0:bad["after"]["sha256"]="";break;
                    case 1:bad["before"]["sha256"]="";break;
                    case 2:bad["shapes"][0]=bad.at("shapes").at(1);break;
                    case 3:bad["shapes"][0][0]=0;break;
                    case 4:rows[6][5]=1;break;
                    case 5:rows[0][5]=1;break;
                    case 6:rows[0][9]=0.5;break;
                    case 7:rows[0][9]=-1;break;
                    case 8:rows[0][6]=2;break;
                    case 9:rows[5][6]=0;break;
                    case 10:rows[5][8]=16777216;break;
                    case 11:rows[3][4]=0;break;
                    case 12:rows[1][3]=seeds;break;
                    case 13:rows[1][2]=128;break;
                    case 14:rows.erase(0);break;
                    default:bad["extra"]=true;
                }
                bool failed=false;
                try{(void)verify(bad,forms,seeds);}catch(const std::exception&){failed=true;}
                require(failed,"accepted malformed trial");
                bad=entry;
            }
        }
        const auto receipts=json(root()/"experiments/hidden-kv/pairs.json");
        const auto api=json(root()/"models/glm54-pair/measurements.json");
        const auto& requests=api.at("sets").at("speed").at("requests");
        verify_model(receipts,requests);
        for(unsigned k=0;k<14;++k){
            auto bad=receipts;
            auto& first=bad.at("after").at(0);
            switch(k){
                case 0:first["hashes"][1]="";break;
                case 1:first["token"]=1;break;
                case 2:first["score"]=1;break;
                case 3:first["compared"][1]=1;break;
                case 4:first["diverged"][0]=1;break;
                case 5:first["task"]="";break;
                case 6:first["length"][0]=319;break;
                case 7:first["cached"][1]=1;break;
                case 8:first["request"]="";break;
                case 9:first["hashes"].erase(1);break;
                case 10:bad["before"][2]["prompt"]=0;break;
                case 11:bad["before"][1]["score"]=321;break;
                case 12:bad["after"].erase(1);break;
                default:first["extra"]=1;
            }
            bool failed=false;
            try{verify_model(bad,requests);}catch(const std::exception&){failed=true;}
            require(failed,"accepted malformed pair");
        }
        std::cout<<"Changes in "<<hidden<<" masked cases: "<<changed<<" -> 0. Visible controls: "
                 <<live<<". Matching repeated answers: 0/4 -> 4/4. Rejected 46 invalid results.\n";
    });
}
