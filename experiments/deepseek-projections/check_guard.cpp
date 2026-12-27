// SPDX-License-Identifier: MIT
#include "strix_guard.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <initializer_list>
static void require(bool v) { if (!v) std::abort(); }
int main() {
    using namespace strix_moe;
    alignas(16) float x[32]{}, y[32]{}, p[32]{};
    int32_t plan[64]{};
    unsigned tests=0, accepted[3]{};
    for (unsigned policy=0; policy<=3; ++policy)
        for (int type=0; type<=41; ++type)
            for (unsigned n=1; n<=16; ++n)
                for (bool gate:{true,false}) {
                    Input v=gate?Input{x,p,x,plan,x,y,1152,5120,n,6*n,5120,6,10.f,type}
                                :Input{x,nullptr,nullptr,plan,x,y,2560,2304,n,6*n,2304,1,0.f,type};
                    auto bad=[&](auto field,auto value) {
                        auto b=v;
                        b.*field=value;
                        require(select(b,policy)==stock);
                        ++tests;
                    };
                    bad(&Input::plan,nullptr); bad(&Input::x,nullptr); bad(&Input::x,x+1);
                    bad(&Input::y,nullptr); bad(&Input::w,nullptr);
                    bad(&Input::m,v.m+1); bad(&Input::k,v.k+1); bad(&Input::per,v.per+1);
                    bad(&Input::slots,6*n-1); bad(&Input::step,v.step+1);
                    bad(&Input::clamp,7.f); bad(&Input::clamp,std::numeric_limits<float>::quiet_NaN());
                    if (gate) { bad(&Input::scale,nullptr); bad(&Input::up,nullptr); }
                    else { bad(&Input::scale,p); bad(&Input::up,p); }
                    const auto path=select(v,policy);
                    ++tests;
                    if(path!=stock) {
                        require(policy==1||policy==2);
                        require(n>=2&&n<=6);
                        ++accepted[policy];
                    }
                }
    require(accepted[1]==7 && accepted[2]==20);
    std::printf("dispatch checks=%u selected=%u,%u\n",tests,accepted[1],accepted[2]);
}
