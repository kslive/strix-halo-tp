#include "../../experiments/verified-drafts/requests.hpp"
#include <sstream>
int main(){
    size_t n=0;
    for(unsigned seed:{1u,37u,4892u,4289u,99999u,100000u}){
      for(auto key:{"deliver","exclude","bundle","edit_py","migration","ledger","flagged","locate","archive","warehouse"}){
        std::string name=key;
        auto t=external_case("bench-pair","qwen",name,seed);
        const auto prompt=str(t.spec.at("body").at("messages")[0].at("content"));
        Stream s;s.done=true;s.finish="stop";
        if(name=="deliver"||name=="exclude"||name=="bundle"){
           s.finish="tool_calls";
           Json orders=Json::array();
           std::istringstream lines(prompt);
           Text line;
           while(std::getline(lines,line))if(line.starts_with("P")&&line.find(", D")!=Text::npos&&!line.ends_with("HOLD")){
               auto at=line.find(", ");
               orders.push_back({{"parcel",line.substr(0,at)},{"destination",line.substr(at+2)}});
           }
           require(orders.size()==(name=="deliver"?4u:name=="exclude"?5u:11u),"parse orders");
           if(name=="bundle")s.calls[0]={"send_manifest",Json{{"service","rail"},{"parcels",orders}}.dump()};
           else for(size_t i=0;i<orders.size();i++)s.calls[i]={"route_parcel",orders[i].dump()};
        }else if(name=="edit_py"||name=="migration"){
           s.content=prompt.substr(prompt.find("\n\n")+2);
           auto old=Text(name=="edit_py"?"LegacyMetric":"audit_logs"),nw=Text(name=="edit_py"?"Metric":"history");
           size_t edits=0;
           for(auto i=s.content.find(old);i!=Text::npos;i=s.content.find(old,i+nw.size())){
                s.content.replace(i,old.size(),nw);++edits;
           }
           require(edits==(name=="edit_py"?17:16),"edit count");
        }else if(name=="ledger"||name=="flagged"){
          std::istringstream lines(prompt.substr(prompt.find("active\n")+7));
          Text code,flag;int amount;
          Json rows=Json::array();
          while(lines>>code>>amount>>flag)if(name=="ledger"||amount>=400)
              rows.push_back({{"amount",amount},{"active",flag=="on"},{"ref",code}});
          require(rows.size()>=10,"rows");s.content=rows.dump();
        }else{
           auto start=prompt.find("invoice ");
           require(start!=Text::npos,"missing invoice");
           start+=8;
           const auto index=prompt.substr(start,prompt.find('.',start)-start);
           require(index.size()==4 || index.size()==5,"invoice length");
           if(name=="warehouse"){
               require(std::count(prompt.begin(),prompt.end(),'\n')==11201,"warehouse size");
               if(seed==4289u)require(index=="11942","five digit invoice");
           }
           auto token=prompt.find("\ninvoice "+index+" ref ");
           require(token!=Text::npos,"missing reference");
           token=prompt.find("ref ",token)+4;
           s.content=prompt.substr(token,prompt.find('\n',token)-token);
        }
        require(t.valid(s),"expected example rejected");n++;
        auto truncated=s;truncated.finish="length";require(!t.valid(truncated),"accepted truncation");n++;
        if(s.calls.size()>1){
            auto swapped=s;std::swap(swapped.calls[0],swapped.calls[1]);
            require(!t.valid(swapped),"swapped calls");++n;
        }
        if(!s.calls.empty()){
           s.calls[0].second="{}";require(!t.valid(s),"accepted empty call");
        }else{
           s.content+=".";require(!t.valid(s),"accepted trailing text");
        }
        ++n;
      }
    }
    std::cout<<"passed "<<n<<"\n";
    return 0;
}
