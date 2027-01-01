// SPDX-License-Identifier: MIT
#include "../../experiments/verified-drafts/requests.hpp"
#include <map>
#include <sstream>
#include <set>
int main() {
    unsigned count=0;
    for(unsigned seed : {1U,692U,437U,100000U}) {
        for(auto family:{"qwen","glm","muse","deepseek"}){
            std::set<std::string> requests;
            Text original;
            std::map<Text,Text> first_manifest;
            unsigned initial=0,follow=0;
            for(auto name:{"chat_new","chat_one","chat_two","chat_fork","chat_switch","chat_branch","chat_back","chat_fix","chat_later","chat_four"}) {
                const auto t=chat_case("model",family,name,seed);
                const auto& body=t.spec.at("body");
                require(body.at("temperature")==0 && body.at("max_tokens")==35 && body.at("stream")==true,"protocol");
                const auto& m=body.at("messages");
                const bool changed=Text(name)=="chat_fix" || Text(name)=="chat_later";
                const bool other=Text(name)=="chat_switch" || Text(name)=="chat_branch";
                if(m.size()==1)++initial;else ++follow;
                require(requests.insert(m.dump()).second,"duplicate");
                require(m.size()%2==1,"odd number of messages");
                std::map<Text,Text> rows;
                std::istringstream input(str(m.at(0).at("content")));
                Text line,code,ref;
                while(std::getline(input,line)){
                    std::istringstream words(line);
                    if(line.starts_with("invoice ")){
                        Text p,q;words>>p>>code>>q>>ref;
                        require(q=="ref" && rows.emplace(code,ref).second,"ledger structure");
                    }
                }
                require(rows.size()==384,"missing rows");
                if(first_manifest.empty())first_manifest=rows;
                unsigned different=0;
                for(auto& [key,value]:rows){
                    if(first_manifest.at(key)==value)continue;
                    if(changed)require(key=="3011","unexpected correction");
                    ++different;
                }
                if(other)require(different>375,"stale list");
                else require(different==(changed?1u:0u),"incorrect source rows");
                for(unsigned i=0;i<m.size();i+=2) {
                    const auto query=str(m.at(i).at("content"));
                    require(m.at(i).at("role")=="user" && query.ends_with("."),"request");
                    ref=rows.at(query.substr(query.size()-5,4));
                    if(i+1<m.size())require(m.at(i+1).at("role")=="assistant" && m.at(i+1).at("content")==ref,"history");
                }
                Stream resp;resp.content=ref;resp.done=true;resp.finish="stop";
                require(t.valid(resp),"correct");
                resp.done=false;require(!t.valid(resp),"unfinished");
                resp.done=true;resp.content+=".";require(!t.valid(resp),"trailing text");
                resp.content=rows.at("3003");require(!t.valid(resp),"wrong");
                if(Text(name)=="chat_new")original=ref;
                if(Text(name)=="chat_fix"){
                    resp.content=original;require(!t.valid(resp),"stale");
                }
                resp.content=ref;resp.finish="length";require(!t.valid(resp),"cut");
                ++count;
            }
            require(initial==3 && follow==7,"turn counts");
        }
    }
    std::cout<<count<<" chat prompts validated\n";
    return 0;
}
