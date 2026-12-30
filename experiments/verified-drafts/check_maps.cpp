#include "mapped_draft.hpp"
#include <iostream>
#include <random>
#include <stdexcept>
using namespace strix_fields;
using namespace strix_fields::mapped;
using List=std::vector<std::int32_t>;
struct Code {
    Size VocabSize()const{return 256;}
    List Tokenize(View s)const{return {s.begin(),s.end()};}
    Text TokenText(int x)const{return Text(1,char(x));}
    Text Decode(std::span<const std::int32_t> v)const{return {v.begin(),v.end()};}
};
namespace {
Size tested=0;
void verify(bool ok){
    if(!ok)throw std::runtime_error("projection case "+std::to_string(tested));
    ++tested;
}
void check(View request, View output,Size offset){
    Code codec;
    View request_view=request;
    for(Size i=offset;i<=output.size();++i){
        auto start=output.substr(0,i);
        auto tail=complete_mapping(request_view,start);
        if(tail!=output.substr(i,768).substr(0,tail.size())){
            std::cerr<<i<<" invalid suffix\n";
            verify(false);
        }
        if(i+15<output.size())verify(!tail.empty());
        auto seq=codec.Tokenize(request_view);
        auto next=codec.Tokenize(start);
        seq.insert(seq.end(),next.begin(),next.end());
        auto anchor=seq.back();seq.pop_back();
        for(unsigned n:{0,1,6,9,16,63,64}){
            auto claim=predict(codec,seq,anchor,request_view.size(),n);
            verify(claim.size()<=n);
            verify(codec.Decode(claim)==output.substr(i,claim.size()));
            if(n>=6 && i+16<=output.size())verify(!claim.empty());
        }
    }
}
}
int main(){
    Text intro="<|im_start|>system\nnot a record<|im_end|>\n<|im_start|>user\nRender the rows\n";
    Text ending="<|im_end|>\n<|im_start|>assistant\n";
    for(bool pretty:{false,true}){
        Text sep=pretty?",\n    ":",";
        auto render=[&](int i){
            Text open=pretty?"{\n      ":"{",stop=pretty?"\n    }":"}";
            return open+"\"channel\":\"amber-"+std::to_string(90+i)+"\""+sep+
                "\"ready\":"+(i%3?"true":"false")+sep+"\"capacity\":"+std::to_string(291+i*3)+stop;
        };
        Text input=intro+"channel,capacity,ready\n",output="[";
        Size first=0;
        for(int i=0;i<8;i++){
            input+="amber-"+std::to_string(90+i)+","+std::to_string(291+i*3)+","+(i%3?"yes":"no")+"\n";
            if(i)output+=sep;
            output+=render(i);
            if(i==1)first=output.size();
        }
        check(input+ending,output,first);
        Text changed="["+render(1)+sep+render(3);
        verify(complete_mapping(input,changed).empty());
        auto restored=changed+sep+render(6).substr(0,render(6).find("96")+2);
        verify((restored+complete_mapping(input,restored))==changed+sep+render(6));
        verify(complete_mapping(input,changed+sep+"bad").empty());
        verify(complete_mapping(input,output+"]").empty());
    }
    for(auto [old,fresh]:{std::pair<Text,Text>{"OldQueue","Queue"},{"cache","cache_v2"},
                            {"tasks","jobs"},{"after/","next/"},{"signal","signal"}}){
        auto code=[](View word){
            Text out;
            for(int j=0;j<10;j++)out+="send_data("+Text(word)+", \"tag_"+std::to_string(j)+"\", level=19)\n";
            return out;
        };
        check(intro+code(old)+ending,code(fresh),44);
    }
    verify(!scan("{}").size);
    verify(!scan("{\"k\":[]}").size);
    verify(!scan("{\"k\":\"bad\\\"value\"}").size);
    verify(!scan("{\"x\":12,\"x\":}").size);
    verify(complete_mapping(intro+ending,"<|im_start|>assistant\n").empty());
    Code c;
    std::mt19937 gen(9134);
    for(Size iter=0;iter<20000;++iter){
        Text input,output;
        for(auto* s:{&input,&output}){
            if(iter%2==0)*s="{\"first\":\"v001\",\"score\":2},{\"first\":\"v002\",\"score\":4},";
            const auto n=gen()%300;
            for(Size k=0;k<n;++k)s->push_back(char(gen()%256));
        }
        if(iter%3==0)input=output+input;
        auto t=complete_mapping(input,output);
        verify(t.size()<=768&&complete_mapping(input,output)==t);
        auto v=c.Tokenize(input+output);
        if(!v.empty() && iter%2==1)v[gen()%v.size()]=-1;
        auto got=predict(c,v,int(gen()%260),gen()%(v.size()+4),64);
        verify(got.size()<=64);
    }
    std::cout<<"checked "<<tested<<" projection invariants\n";
}
