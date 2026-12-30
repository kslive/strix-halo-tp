#include "sequence_draft.hpp"
#include <stdexcept>
namespace {
void verify(bool ok){if(!ok)throw std::runtime_error("draft invariant failed");}
}
#include <random>
#include <vector>
#include <iostream>
using namespace strix_repeat;
using List=std::vector<Id>;
List code(Id value){return {4,61,43,value,27,value+81,22};}
void add(List& a,const List& b){a.insert(a.end(),b.begin(),b.end());}
List row(Id value){
   List a{2,55,73,71,7};
   add(a,code(value));
   add(a,{820,93,305,306,712,17,75,60,8});
   return a;
}
Block ask(const List& h,Size split,Size lim){
   verify(!h.empty());
   auto block=propose(Tokens{h}.first(h.size()-1),h.back(),split,lim);
   verify(block.count<=std::min(lim,Block::capacity));
   if(block.count){
      verify(block.source<h.size()-1);
      if(block.period){
          verify(block.period<=144 && block.period>=7);
          verify(block.source+block.period==h.size());
      }else{
          verify(block.source<split && block.count<=split-block.source);
      }
      for(Size i=0;i<block.count;i++)verify(std::find(h.begin(),h.end(),block.ids[i])!=h.end());
   }
   return block;
}
int main(){
   List prefix{28,3,111,20};
   for(Id i=0;i<8;i++){add(prefix,code(200+i));prefix.push_back(1);}
   add(prefix,{7,19,33});
   auto h=prefix;
   add(h,row(200));add(h,row(201));add(h,row(202));
   auto truth=row(203);
   const Size unit=truth.size();
   for(int j=204;j<=207;++j)add(truth,row(j));
   auto b=ask(h,prefix.size(),64);
   std::cout<<"nominal "<<b.period<<' '<<b.count<<std::endl;
   verify(b.count==64 && b.period==unit);
   verify(std::equal(b.ids.begin(),b.ids.begin()+b.count,truth.begin()));
   for(Size i=0;i<=128;i++){
     auto test=ask(h,prefix.size(),i);
     verify(test.count<=truth.size() && std::equal(test.ids.begin(),test.ids.begin()+test.count,truth.begin()));
     verify(!ask(h,h.size()+i,i).count);
   }
   auto minimum=ask(h,h.size()-3,64);verify(!minimum.count);
   List no_copy(420,7);verify(!ask(no_copy,100,61).count);
   List ambiguous=prefix;
   add(ambiguous,code(201));ambiguous.push_back(1);
   add(ambiguous,code(202));ambiguous.push_back(1);
   add(ambiguous,code(990));ambiguous.push_back(1);
   Size start=ambiguous.size();add(ambiguous,row(200));add(ambiguous,row(201));add(ambiguous,row(202));
   auto amb=ask(ambiguous,start,64);
   verify(amb.count<9);
   Size positions=0,same=0;
   for (Id i=203;i<207;i++){
     List answer=row(i);for(Id n=1;n<5;n++)add(answer,row(i+n));
     for(Size j=0;j<unit;j++){
       auto trial=ask(h,prefix.size(),36);
       if(trial.count){
          verify(trial.count+j<=answer.size());++positions;
          same+=std::equal(trial.ids.begin(),trial.ids.begin()+trial.count,answer.begin()+j);
       }
       h.push_back(answer[j]);
     }
   }
   std::cout<<"aligned "<<same<<" / "<<positions<<std::endl;
   List src,changed;
   for(int k=0;k<8;++k){
       List field={50,88,931,351,49,Id(11+k),22,Id(401+k),880,299,626,385,900,365,333,98};
       add(src,field);field[2]=899;add(changed,field);
   }
   List original=src;
   add(original,List(src.begin(),src.begin()+26));
   auto copy=ask(original,src.size(),64);
   verify(copy.period==0 && copy.count==64);
   verify(std::equal(copy.ids.begin(),copy.ids.begin()+copy.count,src.begin()+26));
   List revise=src;
   add(revise,List(changed.begin(),changed.begin()+16));
   auto learned=ask(revise,src.size(),64);
   verify(learned.period==0 && learned.count==64);
   verify(std::equal(learned.ids.begin(),learned.ids.begin()+learned.count,changed.begin()+16));
   List conflict;
   for(int i=1;i<=2;++i){
       add(conflict,List(src.begin(),src.begin()+18));conflict.push_back(i+1);
   }
   const Size both=conflict.size();
   add(conflict,List(src.begin(),src.begin()+18));
   verify(ask(conflict,both,64).count==0);
   std::mt19937 rng(9141);unsigned n=0;
   for(int run=0;run<18000;run++){
     List pattern(1+rng()%170);
     for(auto& x:pattern)x=static_cast<int>(rng()%(run%2?7:16384));
     List v(1+rng()%205);
     for(auto& x:v)x=static_cast<int>(rng()%7);
     auto cut=v.size();
     if(run%2==0){
        for(int i=0;i<4;i++){pattern[rng()%pattern.size()]=rng()%8;add(v,pattern);}
     }
     if(run%9==0)cut=0;
     if(run%13==0)cut=std::size_t(-1);
     auto guard=v;
     Size lim=rng()%82;
     if(run%23==0)lim=std::size_t(-1);
     auto a=ask(v,cut,lim),c=ask(v,cut,lim);
     verify(v==guard && a.ids==c.ids && a.source==c.source && a.period==c.period && a.count==c.count);
     ++n;
   }
   std::cout<<n<<" invariants checked\n";
}
