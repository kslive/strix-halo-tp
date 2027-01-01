// SPDX-License-Identifier: MIT
#include "../../experiments/verified-drafts/requests.hpp"
#include <map>
#include <sstream>
#include <set>
int main(){
    return command([&]{
        Suite suite;
        unsigned count=0;
        for(auto family:{"qwen","glm","muse","deepseek"}){
            for(unsigned seed:{1U,8161U,2551U,8779U,3331U,100000U}){
                const Text model="test-pair";
                for(bool second:{false,true}){
                    Json previous=Json::array();
                    std::set<Text> hashes;
                    std::map<char,unsigned> next;
                    size_t direct=0,changed=0,opened=0;
                    std::istringstream input(read_file((root()/"experiments/dialogue")/(second?"second.txt":"first.txt")));
                    for(Text task;input>>task;){
                        if(task=="warm")continue;
                        const auto t=fixed_task(suite,model,family,task,seed);
                        auto h=build_history(task,seed);
                        require(h.depth==next[h.project]++,"history gap");
                        const auto& body=t.spec.at("body");
                        const auto& m=body.at("messages");
                        require(m.size()==2*h.depth+1 && body.at("temperature")==0 && body.at("max_tokens")==35 && body.at("model")==model,"bad turn");
                        const Text id=h.id(h.index(h.depth));
                        require(id.size()==7 && id.find_first_not_of("0123456789")==Text::npos,"bad identifier");
                        require(str(m.at(0).at("content")).find(id)!=Text::npos,"missing lookup");
                        require(str(m.back().at("content")).find(h.key(h.index(h.depth)))!=Text::npos,"wrong question");
                        for(unsigned i=0;i<h.depth;++i)require(m.at(2*i+1).at("content")==h.id(h.index(i)),"bad reply");
                        auto correct=t.valid;
                        Stream response;
                        response.content=id;response.done=true;response.finish="stop";
                        require(correct(response),"right answer rejected");
                        response.content=id+"x";
                        require(!correct(response),"wrong answer accepted");
                        if(h.project=='x'&&h.index(h.depth)==9){
                            auto old=h;
                            old.project='a';
                            response.content=old.id(9);
                            require(!correct(response),"stale build passed");
                        }
                        bool linear=!previous.empty()&&m.size()==previous.size()+2&&std::equal(previous.begin(),previous.end(),m.begin());
                        if(!h.depth)++opened;else if(linear)++direct;else ++changed;
                        const auto hash=sha256(body.dump());
                        require(hashes.insert(hash).second,"same request");
                        previous=m;
                        ++count;
                    }
                    require(hashes.size()==36 && next.size()==4 && opened==4 && direct==(second?19U:18U) && changed==(second?13U:14U),"check task mix");
                }
            }
        }
        for(const auto name:{"build_z2","build_a00","build_a14","build_b9","build_c8","build_x5","build_a-","build_x0x"}){
            rejects([&]{(void)build_history(name,1);});
        }
        require(count==(1728U),"coverage");
    });
}
