// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Derive a local transformation from the verified suffix. No file format,
// field names, example responses, task selectors or cross-request state.
// Returned bytes are a draft. The complete model must check every token.
namespace strix_weave {
using view = std::string_view;
using text = std::string;
using words = std::vector<view>;
using size = std::size_t;
constexpr size max_in=65536, max_out=8192, max_words=16384;
constexpr size max_period=96, max_stride=96, max_fields=24, max_rounds=6;
inline int group(unsigned char c) noexcept {
    if(c>='0' && c<='9')return 1;
    if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||c>=128)return 2;
    return 0;
}
inline words split(view v,size limit){
    words w;
    w.reserve(std::min<size>(v.size(),512));
    for(size i=0;i<v.size();){
        const auto g=group(static_cast<unsigned char>(v[i]));
        auto j=i+1;
        if(g)while(j<v.size()&&group(static_cast<unsigned char>(v[j]))==g)++j;
        if(j-i>256 || w.size()>=limit || v[i]=='\0')return {};
        w.emplace_back(v.substr(i,j-i));
        i=j;
    }
    return w;
}
// Anchors are three or more verified fields with distinct values.
// A conversion between short enumerations must be deterministic and
// one-to-one on the observed fields. Unknown categories end the draft.
struct binding {
    size from=0,to=0,n=0;
    std::array<std::pair<view,view>,3> table{};
    view value(view v)const noexcept{
        if(!n)return v;
        for(size i=0;i<n;++i)if(table[i].first==v)return table[i].second;
        return {};
    }
    bool remember(view a,view b){
        for(size i=0;i<n;++i){
            if(table[i].first==a)return table[i].second==b;
            if(table[i].second==b)return false;
        }
        if(n==table.size()||a.size()>24||b.size()>24)return false;
        table[n++]={a,b};
        return true;
    }
};
struct lattice {
    const words &src,&out;
    size rounds,width;
    std::array<size,max_fields> change{};
    size fields=0,anchor=0;
    view prev(size c,size t)const noexcept {return out[out.size()-(t+1)*width+c];}
    bool inspect(){
        size best=0;
        for(size c=0;c<width;++c){
            size distinct=1;
            for(size i=1;i<rounds;++i){
                bool novel=true;
                for(size j=0;j<i;++j)if(prev(c,i)==prev(c,j)){novel=false;break;}
                distinct+=novel;
            }
            if(distinct<=1)continue;
            if(fields>=max_fields || !group(static_cast<unsigned char>(prev(c,0)[0])))return false;
            change[fields++]=c;
            if(distinct>best){best=distinct;anchor=c;}
        }
        return best>=3 && 5*fields<=3*width;
    }
    bool direct(size col,size pos,size step)const noexcept{
        for(size k=0;k<rounds;++k)if(prev(col,k)!=src[pos-k*step])return false;
        return true;
    }
    // A rotated period may start part way through a row. Look in both
    // adjacent input rows, preferring exact correspondences. Reject ties.
    bool locate(size c,size at,size step,binding &result)const{
        result.to=c;
        if(c==anchor){result.from=at;return true;}
        const size begin=std::max((rounds-1)*step,at>=step?at-step:0);
        const size end=std::min(at+step+1,src.size());
        for(int pass=0;pass<2;++pass){
            size found=0;
            if(pass && rounds<4)break;
            for(size i=begin;i<end;++i){
                binding z;
                z.from=i;z.to=c;
                if(!pass){
                    if(!direct(c,i,step))continue;
                }else{
                    bool ok=true;
                    for(size j=0;j<rounds&&ok;++j)ok=z.remember(src[i-j*step],prev(c,j));
                    if(!ok||z.n<2||z.n>=rounds)continue;
                }
                result=z;
                if(++found>1)return false;
            }
            if(found)return true;
        }
        return false;
    }
    text forecast(size at,size step,view tail)const{
        std::array<binding,max_fields> map{};
        size first=at,last=at;
        for(size k=0;k<fields;++k){
            if(!locate(change[k],at,step,map[k]))return {};
            first=std::min(first,map[k].from);
            last=std::max(last,map[k].from);
        }
        if(last-first>=step||last+step>=src.size())return {};
        // Cover a complete input period with the span of aligned fields,
        // ending at a separator if the input has one.
        size start=first;
        while(start>last+1-step && start>(rounds-1)*step &&
                group(static_cast<unsigned char>(src[start-1][0])))--start;
        if(start+step>src.size())return {};
        std::array<bool,max_stride> constant{};
        size fixed=0;
        for(size i=0;i<step;++i){
            bool same=true;
            for(size j=1;j<rounds;++j)if(src[start+i]!=src[start+i-j*step])same=false;
            constant[i]=same;fixed+=same;
        }
        if(!fixed)return {};
        // Check a rotated lattice backwards one atom at a time. Stop only
        // at a short, unmatched heading. If any earlier input anchor is
        // present in that heading, it could be a skipped record. Abstain.
        size left=out.size()-rounds*width;
        for(size back=rounds;left;++back){
            size k=fields;
            bool matched=true;
            const size span=std::min(left,width);
            for(size off=0;off<span;++off){
                const size col=width-1-off;
                view expected=prev(col,0);
                if(k&&map[k-1].to==col){
                    const auto &m=map[--k];
                    expected=m.from>=back*step?m.value(src[m.from-back*step]):view{};
                }
                if(out[left-1]!=expected){matched=false;break;}
                --left;
            }
            if(matched)continue;
            if(left>24)return {};
            size bytes=0,comparisons=0;
            for(size t=0;t<left;++t)bytes+=out[t].size();
            if(bytes>96)return {};
            // Include the row at the cut. In a rotated lattice the
            // heading might contain an earlier valid record or its tail.
            for(size t=0;t<left;++t){
                const auto &symbol=out[t];
                if(!group(static_cast<unsigned char>(symbol[0])))continue;
                for(size j=back;j<=at/step;++j){
                    if(++comparisons>8192||symbol==src[at-j*step])return {};
                }
            }
            break;
        }
        text s;
        s.reserve(256);
        size confirmed=0;
        for(size dist=step;start+step+dist<=src.size()&&s.size()<max_out;dist+=step){
            bool good=true;
            for(size j=0;j<step;++j){
                if(constant[j]&&src[start+j]!=src[start+dist+j]){good=false;break;}
            }
            if(!good)break;
            const size old=s.size();
            size k=0;
            for(size col=0;col<width;++col){
                view part=prev(col,0);
                if(k<fields&&col==map[k].to){
                    const auto &m=map[k++];
                    const auto nv=src[m.from+dist];
                    if(group(static_cast<unsigned char>(nv[0]))!=group(static_cast<unsigned char>(src[m.from][0]))){good=false;break;}
                    part=m.value(nv);
                }
                if(part.empty()){good=false;break;}
                if(s.size()+part.size()>max_out){good=false;break;}
                s+=part;
                if(k==fields&&map[k-1].to==col)confirmed=s.size();
            }
            if(!good){s.resize(old);break;}
        }
        // A rotation may include the opening bytes of another row. Do
        // not predict any suffix beyond the last mapped field.
        if(confirmed>s.size())return {};
        s.resize(confirmed);
        if(s.size()<=tail.size()||s.compare(0,tail.size(),tail)!=0)return {};
        s.erase(0,tail.size());
        return s;
    }
    text solve(view tail,size &budget)const{
        const auto recent=prev(anchor,0);
        text candidate;
        for(size i=2*(rounds-1);i+2<src.size();++i){
            if(src[i]!=recent)continue;
            const size bound=std::min({max_stride,i/(rounds-1),src.size()-i-1});
            for(size step=2;step<=bound;++step){
                if(!budget)return {};
                --budget;
                if(!direct(anchor,i,step))continue;
                auto s=forecast(i,step,tail);
                if(s.empty())continue;
                if(!candidate.empty()&&candidate!=s)return {};
                candidate=std::move(s);
            }
        }
        return candidate;
    }
};
inline text propose(view input,view verified){
    if(input.size()<8||input.size()>max_in||verified.size()<24||verified.size()>max_out)return {};
    auto out=split(verified,4096);
    if(out.size()<15)return {};
    view tail;
    if(group(static_cast<unsigned char>(out.back()[0]))){tail=out.back();out.pop_back();}
    auto src=split(input,max_words);
    if(src.size()<8)return {};
    size budget=32768,attempts=0;
    for(size width=5;width<=std::min(max_period,out.size()/3);++width){
        for(size r=std::min(max_rounds,out.size()/width);r>=3;--r){
            lattice z{src,out,r,width};
            if(!z.inspect())continue;
            if(++attempts>14||!budget)return {};
            auto result=z.solve(tail,budget);
            if(result.size()>=12)return result;
        }
    }
    return {};
}
} // namespace strix_weave
