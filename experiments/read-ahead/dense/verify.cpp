#include <array>
#include "strix27.hpp"
#include <cstdio>
int main() {
  using namespace strix27;
  if (setting(nullptr) || setting("") || setting("4") || setting("21") ||
      setting("01") || setting("200") || setting("90") ||
      setting("20") != 20 || setting("40") != 40 || setting("80") != 80) return 1;
  unsigned accepted=0, cases=0;
  for (auto r : {0, 1, 16, 20, 32, 40, 80, 81}) {
    for (unsigned count=0; count <= 9*5120+1; ++count) {
      for (auto hint : {0, 1, 15, 16, 31, 32, 3<<20, 8<<20, (8<<20)+16}) {
        bool ok = row_shape(count*4, hint, r);
        bool expected = (r == 20 || r == 40 || r == 80) && count>0 &&
            count%5120==0 && count/5120<=8 && (hint==16 || hint==32 || hint==(3<<20) || hint==(8<<20));
        if(ok!=expected) return 2;
        ++cases; accepted+=ok;
      }
    }
  }
  std::printf("shape tests %u accepted %u\n",cases,accepted);
  return accepted==96 ? 0 : 3;
}
