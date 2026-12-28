// SPDX-License-Identifier: MIT
// Pipeline a Q6_K vocabulary projection with its two-rank exchange.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <iterator>

struct ds41_decoder;
namespace strix_vocab {
bool capable(const ds41_decoder*);
constexpr unsigned vocabulary=129280, first=64768, second=vocabulary-first;
constexpr unsigned dim=5120, row_bytes=(dim/256)*210;
constexpr unsigned max_rows=5;
constexpr unsigned max_parts=3;
constexpr unsigned parse(const char* x) noexcept {
    return x && *x && !x[1] && *x>='1' && *x<='4' ? unsigned(*x-'0') : 0u;
}
inline unsigned mode() {
    static const unsigned value=parse(std::getenv("STRIX_DSPARK_VOCAB"));
    return value;
}
// A pair has just one drafter. Both send all five slots, including the
// zeroed ones, and only slots before tail are tokens. Full blocks, an
// unpatched peer, a disagreement or a missing tensor retain one gather.
constexpr std::int32_t tag(unsigned p,bool sampled) {
    return p>=1 && p<=4 ? 0x564f0100+static_cast<std::int32_t>(p)+(sampled?16:0) : 0;
}
template<class Block>
inline bool offer(Block& b,unsigned p,bool ready,bool sampled) {
    static_assert(std::size(Block{}.drafts)==5);
    const auto code=tag(p,sampled);
    if (!ready || !code || b.tail<0 || b.tail>=5 || b.drafts[4]) return false;
    b.drafts[4]=code;
    return true;
}
template<class Block>
inline unsigned agree(const Block& own,const Block& peer,unsigned p,bool proposed) {
    if (!proposed || !tag(p,false) || own.tail<0 || own.tail>=5 || peer.tail<0 ||
        peer.tail>=5 || own.drafts[4]!=peer.drafts[4] ||
        (own.drafts[4]!=tag(p,true) && own.drafts[4]!=tag(p,false))) return 0;
    return (own.tail==0)!=(peer.tail==0) ? p : 0;
}
struct Schedule {
    unsigned order{},rows{};
    bool applies(unsigned n) const noexcept {
        return order>=1 && order<=4 && n>=2 && n<=max_rows && n==rows;
    }
};
inline thread_local Schedule active{};
class Scope {
    Schedule prior;
public:
    Scope(unsigned order,unsigned rows): prior(active) { active={order,rows}; }
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope() { active=prior; }
};
struct Part {
    // All nonterminal chunks have equal width on both ranks.
    unsigned start,left,right;
    constexpr unsigned cols(unsigned rank) const { return rank ? right : left; }
    constexpr unsigned offset(unsigned rank) const { return rank ? first+start : start; }
    constexpr unsigned merged() const { return left+right; }
    constexpr unsigned source(unsigned n,unsigned row,unsigned rank) const {
        return n*2*start+row*merged()+(rank?left:0u);
    }
    constexpr unsigned dest(unsigned row,unsigned rank) const {
        return row*vocabulary+offset(rank);
    }
};
constexpr unsigned parts(unsigned mode) { return mode==4 ? 3u : 2u; }
constexpr Part piece(unsigned mode,unsigned i) {
    const unsigned cut=256u*(mode==2?168u:mode==3?189u:126u);
    const unsigned cut2=256u*210;
    if (i==0) return {0,cut,cut};
    if (mode==4 && i==1) return {cut,cut2-cut,cut2-cut};
    const auto last=mode==4?cut2:cut;
    return {last,first-last,second-last};
}
constexpr bool fits(unsigned rank,unsigned width,std::uint64_t total,
                    std::uint64_t bytes,std::uint64_t window) {
    const unsigned rows=rank?second:first;
    return rank<2 && width==dim && total==rows &&
           bytes==std::uint64_t(rows)*row_bytes &&
           window>=16+max_rows*first*sizeof(float);
}
} // namespace strix_vocab
