#include <algorithm>
#include <span>
#include <cmath>
#include <cstdlib>
#include <cassert>
#include <array>
#include <limits>
#include <random>

#include "prefix.inc"

int main(int argc, char **argv){
  assert(argc==2);
  const int mode=std::atoi(argv[1]);
  std::mt19937 engine(185);
  unsigned better=0,shorter=0;
  for(unsigned n=1;n<=7;++n){
    std::array<float,7> a{};
    auto span=std::span<const float>(a.data(),n);
    for(unsigned i=0;i<10000;++i) {
      for(float& p:a) p=float(engine()%10001)/10000.F;
      const unsigned baseline=1+(engine()%n);
      unsigned val=StrixPrefix(span,baseline,(19+(engine()%37))/1000.);
      assert(val>=1&&val<=n);
      if(mode==0) assert(val==baseline);
      better+=val>baseline;shorter+=val<baseline;
      int j=engine()%n;
      a[j]=(i%3==0)?NAN:(i%3==1)?-0.1F:2.F;
      assert(StrixPrefix(span,baseline,.035)==baseline);
    }
    a.fill(0.F);
    if(mode>0)assert(StrixPrefix(span,n,.019)==1);
    a.fill(1.F);
    assert(StrixPrefix(span,n,NAN)==n);
    assert(StrixPrefix(span,n,-1)==n);
  }
  assert(StrixPrefix({},0,.035)==0);
  assert(mode==0||(better&&shorter));
}
