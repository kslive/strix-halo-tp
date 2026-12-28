// SPDX-License-Identifier: MIT
// Optional split of one combined TP2 collective per layer. A shared
// decision is required before either rank can change the exchange count.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <iterator>
namespace strix_split {
constexpr unsigned parse(const char* x) noexcept {
    return x && *x && !x[1] && *x>='1' && *x<='4' ? unsigned(*x-'0') : 0u;
}
inline unsigned mode() {
    static const unsigned value=parse(std::getenv("STRIX_DSPARK_SPLIT"));
    return value;
}
// A greedy block transmits five slots. Only a position past the live
// drafts can carry an offer. The original code clears every unused slot.
// The tag is outside the token vocabulary. Neither tail nor RNG changes.
constexpr std::int32_t tag(unsigned p) {
    return p>=1 && p<=4 ? 0x53500100+static_cast<std::int32_t>(p) : 0;
}
template<class Block>
inline bool offer(Block& b,unsigned p,bool resident,bool sampled) {
    static_assert(std::size(Block{}.drafts)==5);
    if (!resident || sampled || !tag(p) || b.tail<0 || b.tail>=5 || b.drafts[4]) return false;
    b.drafts[4]=tag(p);
    return true;
}
template<class Block>
inline unsigned agree(const Block& own,const Block& peer,unsigned p,bool proposed) {
    if (!proposed || !tag(p) || own.tail<0 || own.tail>=5 || peer.tail<0 || peer.tail>=5 ||
        own.drafts[4]!=tag(p) || peer.drafts[4]!=tag(p)) return 0;
    // Exactly one drafter. An empty block is evaluated by the stock path.
    if ((own.tail==0)==(peer.tail==0))return 0;
    const auto rows=static_cast<unsigned>(own.tail+peer.tail)+1;
    if ((p==3 && rows>3) || (p==4 && rows<4)) return 0;
    return p==2 ? 2 : 1;
}
struct Schedule {
    unsigned order{},rows{};
    bool applies(unsigned n) const noexcept {
        return (order==1||order==2) && n>=2 && n<=5 && n==rows;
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
} // namespace strix_split
