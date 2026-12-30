#include "mirrored.hpp"
#include <stdexcept>
struct Config {
    float temperature{};
    bool penalties{},random{},logprobs{},reasoning_budget{};
    bool penalties_enabled() const { return penalties; }
    bool uses_random_sampling() const { return random; }
};
int main(){
    for(unsigned flags=0;flags<32;++flags){
        Config cfg{flags&1u ? .7f:0.f,bool(flags&2u),bool(flags&4u),bool(flags&8u),bool(flags&16u)};
        for(unsigned n=0;n<4;++n){
            if(allow_mirrored(cfg,n)!=(n==1 && flags==0))return 1;
        }
    }
    std::puts("mirrored 128");
}
