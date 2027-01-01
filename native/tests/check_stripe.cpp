// SPDX-License-Identifier: MIT
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../experiments/striped-load/stripe.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
using namespace strix_stripes;
static size_t cases=0, messages=0, lengths=0;
template<size_t Unit, size_t A, size_t B>
void model(size_t n, bool literal) {
    std::vector<unsigned char> original,lhs,rhs;
    if (literal) {
        original.resize(n);
        lhs.resize(n,23);
        rhs.resize(n,71);
        for (size_t i=0;i<n;++i) original[i]=(i*311+i/97)%251;
    }
    size_t position=0;
    bool ok=blocks<Unit,A,B>(n,[&](Block block){
        assert(block.start==position && block.count()>0 && block.count()<=n-position);
        assert(block.offset(0)==position && block.offset(1)==position+block.bytes[0]);
        std::array<size_t,2> done{};
        const bool sent=block.send<Unit>([&](Block::Link part){
            assert(part.width>0 && part.width<=Unit && part.width%16==0);
            std::vector<unsigned char> wire;
            if(literal) wire.resize(part.width*2,0);
            for (int rank:{0,1}) {
                const size_t count=part.valid[rank];
                assert(count<=part.width && count<=block.bytes[rank]-done[rank]);
                if (!count) { assert(done[rank]==block.bytes[rank]); continue; }
                assert(done[rank]==part.index);
                const size_t src=block.offset(rank)+part.index;
                assert(valid(rank,n,src,count));
                if(literal) std::copy_n(original.data()+src,count,wire.data()+rank*part.width);
                done[rank]+=count;
            }
            if(literal) for (int peer:{0,1}) {
                auto k=part.valid[peer];
                if(k) for(auto* dst:{lhs.data(),rhs.data()})
                    std::copy_n(wire.data()+peer*part.width,k,dst+block.offset(peer)+part.index);
                for(size_t j=k;j<part.width;++j) assert(wire[peer*part.width+j]==0);
            }
            ++messages;
            return true;
        });
        assert(sent && done==block.bytes);
        position+=block.count();
        return true;
    });
    assert(ok==(n>0) && position==n && lhs==original && rhs==original);
    ++cases;
    lengths+=n;
}
int main() {
    Hello h,g;
    std::string hex(64,'a');
    assert(h.fill(hex) && g.fill(hex) && g.plan==h.plan && g.id==h.id);
    assert(g.fill(std::string(64,'b')) && g.id!=h.id);
    assert(!g.fill(std::string(64,'X')) && !g.fill(hex+"f") && !g.fill(hex.substr(1)));
    assert(!valid(2,1,0,1) && !valid(-1,1,0,1) && !valid(0,0,0,0));
    assert(!valid(1,UINT64_MAX,0,1) && !valid(1,4,5,1) && !valid(0,4,1,4));
    assert(valid(1,INT64_MAX,INT64_MAX-8,8));
    int calls=0;
    assert((!blocks<16,3,2>(302,[&](Block){return ++calls<3;})));
    assert(calls==3);
    calls=0;
    Block stop{0,{80,18}};
    assert(!stop.send<16>([&](auto){return ++calls<3;}) && calls==3);
    for(size_t n=0;n<4196;++n){
        model<32,main_slots,peer_slots>(n,true);
        model<16,12,12>(n,true);
        model<64,12,6>(n,true);
    }
    for(size_t n=packet;n<4097*packet;n+=packet)
        for(size_t d:{0,1,13,35}) model<packet,main_slots,peer_slots>(n-d,false);
    std::printf("stripe %zu layouts %zu packets %zu bytes\n",cases,messages,lengths);
}
