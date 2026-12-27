#include "strix_control_ring.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <random>
#include <stdexcept>
using strix::control::Ring;

static void check(bool valid) {
    if (!valid) throw std::runtime_error("control ring mismatch");
}
template<typename F> void reject(F f){
    try {f();} catch (const std::exception&) {return;}
    throw std::runtime_error("invalid control accepted");
}
struct Held {
    Ring::Ticket info{};
    std::array<std::uint64_t,8> sent{};
    std::uint32_t size{};
};
int main(){
    std::mt19937_64 random(2174);
    std::size_t verified=0;
    for(std::uint32_t cap:{1U,2U,7U,64U,1024U,2048U}){
        Ring ring;
        std::uint64_t x=17;
        reject([&]{ring.initialize(0);});
        reject([&]{ring.initialize(65537U);});
        reject([&]{ring.take(&x,8);});
        reject([&]{ring.complete(0);});
        ring.initialize(cap);
        reject([&]{ring.initialize(2);});
        reject([&]{ring.take(nullptr,8);});
        reject([&]{ring.take(&x,7);});
        reject([&]{ring.take(&x,65);});
        check(ring.size_bytes()==64U*cap);
        std::deque<Held> active;
        auto consume=[&]{
            const auto& front=active.front();
            check(!std::memcmp(front.sent.data(),front.info.address,front.size));
            ring.complete(front.info.id);
            active.pop_front();
            ++verified;
        };
        for(unsigned i=0;i<50000;++i){
            if(active.size()==cap){
                reject([&]{ring.take(&x,8);});
                if(cap>1U)reject([&]{ring.complete(active.back().info.id);});
                consume();
            }
            std::array<std::uint64_t,8> temporary{};
            for(auto& q:temporary)q=random();
            std::uint32_t size=(i%3U)?64U:8U;
            const auto slot=ring.take(temporary.data(),size);
            check(Ring::is_control(slot.id)&&!Ring::is_control(i));
            check(reinterpret_cast<uintptr_t>(slot.address)%64U==0U);
            active.push_back({slot,temporary,size});
            temporary.fill(0);
            if(i%5U==4U)consume();
        }
        while(!active.empty())consume();
        reject([&]{ring.complete(UINT64_C(0xffffffffffff0000));});
    }
    std::printf("verified %zu control transfers\n",verified);
}
