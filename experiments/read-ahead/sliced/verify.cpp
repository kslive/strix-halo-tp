// SPDX-License-Identifier: MIT
#include "strix_sliced.hpp"
#include <array>
#include <cstdio>
#include <stdexcept>
using namespace strix_sliced;

int main() {
    constexpr std::array<std::size_t,15> shapes{
        0, 1, 256, 512, 2048, 5119, 5120, 5121, 6144, 8703, 8704, 8705,
        10240, 17408, 34816};
    unsigned tests = 0, hits = 0, iq_hits = 0;
    for (unsigned mode=0;mode<6;++mode)
        for (auto m:shapes) for (auto k:shapes) for (unsigned b=0;b<=32;++b) {
            Grid expected=Grid::original;
            if (mode>=1 && mode<=3) {
                if (b==5 && m==8704 && k==5120)
                    expected=mode==3 ? Grid::two_tiles : Grid::two_rows;
                if (mode>=2 && b==3 && m==8704 && k==5120) expected=Grid::two_tiles;
                if (mode>=2 && b==5 && m==5120 && k==8704) expected=Grid::four_rows;
            }
            if (schedule(mode,b,m,k)!=expected) throw std::runtime_error("dispatch");
            if (expected!=Grid::original) {
                ++hits;
                const unsigned group=expected==Grid::two_rows?16:64;
                if (m%group || k%256) throw std::runtime_error("incomplete tile");
            }
            IqGrid iq=IqGrid::original;
            if (mode==1 || mode==2) {
                if (b==3 && m==8704 && k==5120) iq=IqGrid::up3;
                if (b==6 && m==8704 && k==5120) iq=IqGrid::up6;
                if (mode==2 && b==7 && m==8704 && k==5120) iq=IqGrid::up7;
                if (mode==2 && b==5 && m==5120 && k==8704) iq=IqGrid::down5;
            }
            if (iq_schedule(mode,b,m,k)!=iq) throw std::runtime_error("IQ dispatch");
            if (iq!=IqGrid::original) {
                ++iq_hits;
                if (m%64 || k%256) throw std::runtime_error("IQ alignment");
            }
            ++tests;
        }
    if (hits!=7 || iq_hits!=6) throw std::runtime_error("dispatch coverage");
    std::printf("FFN dispatch %u checks, %u Q5 and %u IQ4 cases\n",tests,hits,iq_hits);
}
