#include <field_draft.hpp>
#include <random>
#include <stdexcept>
namespace {
void verify(bool ok){if(!ok)throw std::runtime_error("draft invariant failed");}
}
#include <iostream>
using namespace strix_fields;
using List=std::vector<std::int32_t>;
struct Code {
    Size VocabSize()const{return 256;}
    List Tokenize(View s)const{return {s.begin(),s.end()};}
    Text TokenText(int x)const{return Text(1,char(x));}
    Text Decode(std::span<const std::int32_t> v)const{return {v.begin(),v.end()};}
};
Text emit(View key,View city,bool swap){
    Text first="<parameter=to>\n"+Text(city)+"\n</parameter>\n";
    Text second="<parameter=ref>\n\""+Text(key)+"\"\n</parameter>\n";
    Text extra="<parameter=mode>\nstandard\n</parameter>\n";
    return "<tool_call>\n<function=order>\n"+extra+(swap?first+second:second+first)+"</function>\n";
}
int main(){
    Code c;
    Text input="<|im_start|>system\nhidden\n<|im_end|>\n<|im_start|>user\nTest this list:\n"
               "R001, NE\nR002, CW\nR003, SE\n<|im_end|>\n";
    Size tested=0;
    for(auto swap:{false,true}) {
        auto body=emit("R001","NE",swap),next=emit("R002","CW",swap);
        Text prefix=body+Text(close)+"\n";
        for(Size i=tool.size();i<next.size();++i){
            auto observed=prefix+next.substr(0,i);
            verify(complete(input,observed)==next.substr(i));
            auto ids=c.Tokenize(input+observed);
            auto anchor=ids.back();ids.pop_back();
            for(auto cap:{0u,3u,4u,7u,27u,64u,512u}){
                const auto claim=suggest(c,ids,anchor,input.size(),cap);
                verify(claim.size()<=cap);
                if(!claim.empty())verify(c.Decode(claim)==next.substr(i,claim.size()));
                if(cap>=7 && next.size()-i>=7)verify(!claim.empty());
                ++tested;
            }
        }
        auto open=prefix+Text(tool);
        verify(complete("R001, NE\nR002, CW\nR001, NE\nR003, SE",open).empty());
        verify(complete("R001, NE\nR002, CW, OMIT\nR003, SE",open).empty());
        verify(complete("R001, NE\nR002, <cmd>",open).empty());
        verify(complete("R001, NE\nR002, CW",open+"extra").empty());
        verify(complete(input,body).empty());
        verify(complete(input,prefix).empty());
    }
    const Text block="<tool_call>\n<function=report>\n<parameter=keys>\n[\"k01\", \"k02\"";
    const Text rest=", \"k03\", \"k04\"";
    for(Size j=0;j<rest.size();++j){
        verify(complete("k01\nk02\nk03\nk04",block+rest.substr(0,j))==rest.substr(j));++tested;
    }
    verify(complete("k01\nk02\nk03\nk01\nk02\nk99",block).empty());
    verify(complete("k01\nk02\n</parameter>",block).empty());
    std::mt19937 rng(1735);
    for(Size i=0;i<20000;++i){
        Text noisy;
        const int length=int(rng()%260);
        for(int k=0;k<length;++k)noisy+=char(rng()%256);
        auto gen=(i%2?block:emit("R001","NE",false)+Text(close)+Text(tool))+noisy;
        const auto tail=complete(input+noisy,gen);
        verify(tail.size()<=4096);
        verify(tail==complete(input+noisy,gen));
        auto ids=c.Tokenize(input+gen);
        if(i%3==0)ids[rng()%ids.size()]=-1;
        auto out=suggest(c,ids,int(rng()%256),rng()%(ids.size()+4),64);
        verify(out.size()<=64);
        ++tested;
    }
    std::cout<<"field cases "<<tested<<"\n";
}
