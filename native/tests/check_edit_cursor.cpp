// SPDX-License-Identifier: MIT
#include "../../experiments/edit-cursor/paired.hpp"
namespace strix_rewrite::joined {
// Recover a proposal when the current suffix includes a rewritten token.
// Start at several earlier points, each with a shorter observed answer.
// Require a replay through the verified anchor. Keep only a whole block.
// Every returned token still goes through ordinary target verification.
inline candidate overlap(span ids, token anchor, size boundary, size width) noexcept {
    if (ids.size() > 1048576 || boundary > ids.size() || anchor < 0 ||
        width < 6 || width > max_block/2 || ids.size()-boundary < 31) return {};
    candidate choice;
    unsigned votes = 0;
    for (size back : {8U, 12U, 16U, 24U, 32U}) {
        if (ids.size()-boundary < 23 + back) break;
        const auto cut = ids.size()-back;
        const auto old = linked(ids.first(cut), ids[cut], boundary, back+width);
        if (old.n != back+width || old.ids[back-1] != anchor) continue;
        if (!std::equal(old.ids.begin(), old.ids.begin()+back-1, ids.begin()+cut+1)) continue;
        const auto next = old.ids.begin()+back;
        if (votes && !std::equal(next, next+width, choice.ids.begin())) return {};
        if (!votes) {
            std::copy_n(next, width, choice.ids.begin());
            choice.n = width;
            // A replacement in the replayed portion counts as an edit
            // resumed at the start of this block.
            choice.first = old.first > back ? old.first-back : 0;
            choice.changes = old.changes;
        }
        ++votes;
    }
    return votes >= 2 ? choice : candidate{};
}
} // namespace strix_rewrite::joined

namespace strix_rewrite::joined {
// Before widening a speculative edit, predict the preceding block using
// only its first token and the history strictly before it. Every other
// token in that block must match the already committed answer. No extra
// model pass, cache write, sampler transition or cross-request state.
inline candidate confirmed(span ids, token anchor, size boundary, size allowance) noexcept {
    if (boundary > ids.size() || ids.size() - boundary < max_block) return {};
    const auto now = linked(ids, anchor, boundary, allowance);
    if (!now.n) return {};
    const auto cut = ids.size() - max_block;
    const auto prior = linked(ids.first(cut), ids[cut], boundary, max_block - 1);
    if (prior.n != max_block - 1) return {};
    if (!std::equal(prior.ids.begin(), prior.ids.begin() + prior.n,
                    ids.begin() + cut + 1)) return {};
    return now;
}
} // namespace strix_rewrite::joined

#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
namespace {
using namespace strix_rewrite;
using row=std::vector<token>;
void check(bool v){if(!v)throw std::runtime_error("invalid cursor result");}
size slow(const row& all,token next,size boundary){
    if(all.size()>1048576||boundary>all.size()||all.size()-boundary<23||
       boundary<30||next<0)return 0;
    row tail(all.begin()+boundary,all.end());
    tail.push_back(next);
    std::vector<std::pair<size,size>> choices;
    for(size p=24;p+6<=boundary;++p){
        if(boundary-p>4096)continue;
        size n=0;
        while(n<96&&n<p&&n<tail.size()&&all[p-1-n]==tail[tail.size()-1-n])++n;
        if(n>=4)choices.emplace_back(n,p);
    }
    if(choices.size()>32||choices.empty())return 0;
    std::sort(choices.begin(),choices.end());
    if(choices.size()>1&&choices.back().first==choices[choices.size()-2].first)return 0;
    return choices.back().second;
}
}
// Generated IDs, independent of the model vocabulary. A second edit
// follows an earlier change across a variable number of intervening tokens.
void check_joined(){
    using namespace strix_rewrite;
    std::mt19937 rng(7919);
    size recovered_blocks=0, abstained=0;
    size recovered=0,avoided=0,examined=0,passed=0,skipped=0;
    for(unsigned seed=0;seed<128;++seed){
        row before,after;
        std::vector<size> anchors;
        for(unsigned j=0;j<52;++j){
            const bool change=(j+seed)%4!=1;
            auto same=[&](token id){before.push_back(id);after.push_back(id);};
            same(51);same(52);same(3000+static_cast<token>(j));same(70+static_cast<token>(j%3));same(54);same(55);
            same(change?56:57);
            anchors.push_back(after.size()-1);
            before.push_back(90);after.push_back(change?91:90);
            same(58);same(59);same(60);
            const auto width=1+rng()%3;
            for(unsigned k=0;k<width;++k)same(200+static_cast<token>(rng()%401));
            same(61);same(62);same(63);
            if(change)after.push_back(92);
            same(64);same(65);same(66);
            same(2000+static_cast<token>(j));same(67);same(68);same(69);
        }
        row both=before;
        both.insert(both.end(),after.begin(),after.end());
        const auto boundary=before.size();
        for(size j=13;j+4<anchors.size();++j){
            const auto i=anchors[j];
            const auto part=span(both).first(boundary+i);
            const auto anchor=after[i];
            const auto alt=joined::linked(part,anchor,boundary,63);
            const auto raw=predict(part,anchor,boundary,63);
            check(alt.n==63&&alt.first<alt.n&&alt.changes>=2);
            check(std::equal(alt.ids.begin(),alt.ids.begin()+alt.n,after.begin()+i+1));
            const auto older = part.first(part.size()-max_block);
            const auto prev = joined::linked(older,after[i-max_block],boundary,max_block-1);
            const auto actual = joined::confirmed(part,anchor,boundary,63);
            const bool exact = prev.n==max_block-1 &&
                std::equal(prev.ids.begin(),prev.ids.begin()+prev.n,after.begin()+i-max_block+1);
            check(actual.n==(exact?alt.n:0));
            if(exact){
                check(actual.ids==alt.ids && actual.first==alt.first && actual.changes==alt.changes);
                ++passed;
            }else ++skipped;
            // A mismatch in an already emitted token must veto the longer draft.
            auto changed = row(part.begin(),part.end());
            changed[changed.size()-max_block+3]=999999;
            check(!joined::confirmed(changed,anchor,boundary,63).n);
            // Predict independently from five earlier prefixes. Check the
            // replayed prefix and remaining block as two separate spans.
            for(size count:{6,15,31,32}){
                const auto block = joined::overlap(part,anchor,boundary,count);
                row expected;
                size votes=0;
                bool conflict=false;
                for(size gap:{32,24,16,12,8}){
                    const auto from=part.size()-gap;
                    const auto prior=joined::linked(part.first(from),part[from],boundary,count+gap);
                    if(prior.n!=count+gap ||
                       !std::equal(prior.ids.begin(),prior.ids.begin()+gap,after.begin()+i-gap+1))
                        continue;
                    const row future(prior.ids.begin()+gap,prior.ids.begin()+prior.n);
                    if(votes && expected!=future)conflict=true;
                    expected=future;
                    ++votes;
                }
                check(block.n==((votes>=2 && !conflict)?count:0));
                if(block.n){
                    ++recovered_blocks;
                    check(block.first<block.n && block.changes);
                    check(std::equal(expected.begin(),expected.end(),block.ids.begin()));
                    check(std::equal(expected.begin(),expected.end(),after.begin()+i+1));
                }else ++abstained;
                check(!joined::overlap(part,999999,boundary,count).n);
                // The changed token lies within every replayed prefix.
                row noisy(part.begin(),part.end());
                noisy[noisy.size()-4]=999999;
                const auto mismatch=joined::overlap(noisy,anchor,boundary,count);
                check(!mismatch.n);
                ++abstained;
            }
            recovered+=raw.n>0&&!std::equal(raw.ids.begin(),raw.ids.begin()+raw.n,after.begin()+i+1);
            avoided+=alt.ids[0]==90;
            for(size limit:{0,5,6,14,32,63,64,65}){
                const auto p=joined::linked(part,anchor,boundary,limit);
                check(p.n==0||(p.n>=6&&p.n<=limit&&p.n<=max_block&&p.first<p.n));
                check(std::equal(p.ids.begin(),p.ids.begin()+p.n,after.begin()+i+1));
                if(limit<6||limit>max_block)check(!p.n);
                ++examined;
            }
        }
        row duplicate=before;
        duplicate.insert(duplicate.end(),before.begin(),before.end());
        const auto i=anchors[20];
        duplicate.insert(duplicate.end(),after.begin(),after.begin()+i);
        check(!joined::linked(duplicate,after[i],2*boundary,63).n);
    }
    check(recovered_blocks>0 && abstained>0);
    std::cout << recovered_blocks << " agreed blocks and " << abstained << " withheld\n";
    row crowded;
    for(int k=0;k<60;++k)crowded.insert(crowded.end(),{2000+k,11,12,13,14,15,16});
    const auto boundary=crowded.size();
    for(int k=0;k<15;++k)crowded.insert(crowded.end(),{11,12,13,14,15,16});
    crowded.insert(crowded.end(),{2023,11,12,13});
    check(!joined::linked(crowded,14,boundary,63).n);
    check(recovered>3000&&avoided>900&&passed>0);
    std::cout<<passed<<" eligible and "<<skipped<<" withheld after replay\n";
    std::cout<<examined<<" linked width cases, "<<recovered<<" recovered blocks and "
             <<avoided<<" unchanged lead tokens\n";
}
// An insertion follows a different number of variable tokens on each
// repetition. Two possible causes or one counterexample must disable it.
void check_right_boundary(){
    using namespace strix_rewrite;
    size accepted=0,unchanged_count=0,withheld=0;
    for(unsigned key=0;key<80;++key){
        std::mt19937 rng(key+348239);
        for(unsigned mode=0;mode<3;++mode){
            row before,after;
            std::vector<size> anchors;
            std::vector<bool> changed;
            for(unsigned j=0;j<20;++j){
                const bool active=(j+key)%5!=1;
                auto same=[&](token id){before.push_back(id);after.push_back(id);};
                same(80);same(81);same(82);same(83);
                same(active?41:42);
                before.push_back(90);after.push_back(active?91:90);
                same(43);same(44);same(45);same(active?46:47);
                before.push_back(93);after.push_back(mode==1&&active?94:93);
                same(51);same(52);same(53);
                const auto n=4+rng()%4;
                for(unsigned i=0;i<n;++i)same(2000+static_cast<token>(j*100+i));
                anchors.push_back(after.size()-1);
                changed.push_back(active);
                if(active&&(mode!=2||(j!=6&&j!=7)))after.push_back(95);
                same(56);same(57);same(58);same(59);
            }
            row both=before;
            both.insert(both.end(),after.begin(),after.end());
            for(size j=10;j<17;++j){
                const auto pos=anchors[j];
                const auto ids=span(both).first(before.size()+pos);
                const auto guess=joined::linked(ids,after[pos],before.size(),63);
                if(mode){
                    check(!guess.n||guess.ids[0]!=95);
                    ++withheld;
                    continue;
                }
                check(guess.n==63);
                check(std::equal(guess.ids.begin(),guess.ids.begin()+guess.n,after.begin()+pos+1));
                if(changed[j]){check(guess.ids[0]==95);++accepted;}
                else {check(guess.ids[0]==56);++unchanged_count;}
            }
        }
    }
    check(accepted==448&&unchanged_count==112&&withheld==1120);
    std::cout<<accepted<<" linked insertions, "<<unchanged_count<<" preserved and "
             <<withheld<<" conflicting cases\n";
}

namespace tile_test {
// Dry run of the projection loop in experiments/edit-cursor/dense.patch.
// Both halves must see all input channels. Strides can differ. The mock
// records offsets before writing so a bad offset fails before any store.
constexpr std::size_t kMaxDecodeBatch=8;
bool enabled=false;
struct Shape {std::size_t rows, inputs, outputs;};
struct Trace {
    const float* begin;
    float* dest;
    std::size_t next=0, calls=0;
};
void LaunchTile(const Shape& s,const float* input,float* output,
                std::size_t rows,std::size_t out,std::size_t in,Trace& t){
    check(rows>0 && t.next<=s.rows && rows<=s.rows-t.next);
    check(in==s.inputs && out==s.outputs);
    check(input==t.begin+t.next*in && output==t.dest+t.next*out);
    if(enabled && s.rows==16)check(rows==8);
    for(std::size_t i=0;i<rows;++i)
        for(std::size_t j=0;j<out;++j)
            output[i*out+j]=input[i*in+j%in]+static_cast<float>(j);
    t.next+=rows;
    ++t.calls;
}
bool UseTwoTiles(std::size_t rows) {
  return rows == 2 * kMaxDecodeBatch && enabled;
}

// The specialized projections cover eight positions. Preserve the full
// input reduction axis and tile only independent, contiguous output rows.
void LaunchProjection(const Shape& weight, const float* input,
                      float* output, std::size_t batch_size,
                      std::size_t output_size, std::size_t input_size,
                      Trace& stream) {
  if (!UseTwoTiles(batch_size)) {
    LaunchTile(weight,input,output,batch_size,output_size,input_size,stream);
    return;
  }
  for (std::size_t start=0; start<batch_size; start+=kMaxDecodeBatch)
    LaunchTile(weight,input+start*input_size,output+start*output_size,
               kMaxDecodeBatch,output_size,input_size,stream);
}

void offsets(){
    std::size_t verified=0;
    for(bool tiled:{false,true}){
        enabled=tiled;
        for(std::size_t n=1;n<=64;++n)for(std::size_t in:{1,7,32,93})
            for(std::size_t out:{1,3,13,64,127}){
                const Shape s{n,in,out};
                std::vector<float> x(n*in),y(n*out+2,-1.f);
                for(std::size_t i=0;i<x.size();++i)x[i]=static_cast<float>(i);
                Trace t{x.data(),y.data()+1};
                LaunchProjection(s,x.data(),y.data()+1,n,out,in,t);
                check(t.next==n && t.calls==(tiled && n==16 ? 2u : 1u));
                check(y.front()==-1.f && y.back()==-1.f);
                for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<out;++j){
                    check(y[1+i*out+j]==x[i*in+j%in]+static_cast<float>(j));
                    ++verified;
                }
            }
    }
    std::cout<<verified<<" projection offsets checked\n";
}
} // namespace tile_test

int main(){
    tile_test::offsets();
    check_right_boundary();
    check_joined();
    using namespace strix_rewrite;
    std::mt19937 rng(11471);
    size found=0,rejected=0;
    for(unsigned t=0;t<40000;++t){
        const size boundary=rng()%600;
        const size extra=rng()%150;
        row ids(boundary+extra);
        unsigned vocab=1+rng()%23;
        for(auto& id:ids)id=static_cast<token>(rng()%vocab);
        token anchor=static_cast<token>(rng()%vocab);
        if(t%3&&boundary>=31&&extra>23){
            size source=24+rng()%(boundary-29);
            auto copy=std::min({size(3+rng()%105),extra,source-1});
            std::copy_n(ids.begin()+source-copy-1,copy,ids.end()-copy);
            anchor=ids[source-1];
        }
        auto p=locate(ids,anchor,boundary);
        check(p==slow(ids,anchor,boundary));
        if(p)++found;else ++rejected;
        for(auto n:{size(0),size(5),size(6),size(15),size(32),size(64),size(65)}){
            auto a=predict(ids,anchor,boundary,n);
            const auto plus=joined::linked(ids,anchor,boundary,n);
            const auto recovered=joined::overlap(ids,anchor,boundary,n);
            check(!joined::overlap(ids,anchor,ids.size()+1,n).n);
            check(!joined::overlap(ids,-1,boundary,n).n);
            check(!recovered.n || (recovered.n==n && n>=6 && n<=max_block/2 &&
                  recovered.changes && recovered.first<n));
            const auto verified=joined::confirmed(ids,anchor,boundary,n);
            check(!joined::confirmed(ids,anchor,ids.size()+1,n).n);
            check(!verified.n||(verified.ids==plus.ids && verified.n==plus.n &&
                  verified.first==plus.first && verified.changes==plus.changes));
            check(plus.n==0||(n<=max_block&&plus.n<=n&&plus.n>=6&&plus.changes&&plus.first<plus.n));
            check(!joined::linked(ids,-1,boundary,n).n&&!joined::linked(ids,anchor,ids.size()+1,n).n);
            auto b=propose(ids,anchor,boundary,p,n);
            check(a.n==b.n&&a.changes==b.changes&&a.first==b.first&&a.ids==b.ids);
        }
        check(!locate(ids,-1,boundary)&&!locate(ids,anchor,ids.size()+1));
    }
    row ids(5100,18);
    for(size x=0;x<24;++x)ids[5020+x]=token(9847+x);
    check(!locate(ids,18,5000));
    for(auto at:{903,904,905,4994,4995}){
        row test(5040,3);
        for(unsigned j=0;j<20;++j)test[at-20+j]=test[5021+j-1]=token(891+j);
        check(locate(test,910,5000)==0);
        // The last committed token immediately precedes the anchor.
        for(unsigned j=0;j<19;++j)test[5021+j]=token(891+j);
        check(locate(test,910,5000)==slow(test,910,5000));
        check(locate(test,910,5000)==(at>=904&&at<=4994?size(at):0));
    }
    ids.assign(1048577,9);
    check(!locate(ids,9,500));
    check(found>10000&&rejected>10000);
    std::cout<<found<<" unique cursors and "<<rejected<<" rejected or missing cases\n";
}
