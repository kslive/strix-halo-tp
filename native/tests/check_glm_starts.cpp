// SPDX-License-Identifier: MIT
#include "../../experiments/paired-upload/chart.hpp"

using namespace st;
int main(){
    return command([]{
        auto dir=root()/"experiments/paired-upload";
        const auto data=json(dir/"starts.json");
        const auto rows=upload::validate(data);
        for(bool ru:{false,true}){
            const auto body=upload::table(rows,ru);
            require(body.find("11/11")!=Text::npos && body.find("105128263680")!=Text::npos &&
                    !upload::summary(rows,ru).empty(),"incorrect upload summary");
            for(bool phone:{false,true}){
                const auto svg=upload::chart(rows,ru,phone);
                require(svg.ends_with("</svg>\n") && svg.find("LoopAware IQ2")!=Text::npos,"missing chart text");
            }
        }
        // Keep the readable, directly tested headers identical to the additions
        // in the actual engine patch and in the reversible isolated change.
        for(auto path:{dir/"loading.patch",root()/"engines/llama-glm/engine.patch"}){
            auto patch=read_file(path,4<<20);
            for(auto hdr:{"paired_upload.hpp","whole_tensor.hpp"}){
                std::istringstream input(read_file(dir/hdr,1<<20));
                Text line,block;
                while(std::getline(input,line))block+="+"+line+"\n";
                require(!block.empty()&&patch.find(block)!=Text::npos,"upload header does not match patch");
            }
        }
        for(unsigned fault=0;fault<23;++fault){
            auto bad=data;
            auto& first=bad["repeats"][0];
            auto& last=bad["repeats"][15];
            auto& pilot=bad["probes"][1];
            switch(fault){
                case 0:first["ready_ms"]=0;break;
                case 1:last["stage"]="original";break;
                case 2:first["service_swap_peak"][0]=2048u;break;
                case 3:first["service_swap_peak"][1]=nullptr;break;
                case 4:last["weights"]="loop-iq2";break;
                case 5:first["output"][0]=Text(64,'a');break;
                case 6:last["output"][0]=last["output"][1];break;
                case 7:last["correct"]=4;break;
                case 8:pilot["correct"]=3;break;
                case 9:first["peak_buffers"]=1;break;
                case 10:pilot["peak_buffers"]=0;break;
                case 11:pilot["speed_us"][1][1]=1;break;
                case 12:pilot["speed_us"].erase(1);break;
                case 13:pilot["disk_bytes"]=0;break;
                case 14:pilot["split_bytes"]=169727754241ULL;break;
                case 15:last["splits"]=467;break;
                case 16:bad["audits"][1]["disk_check"]=0;break;
                case 17:bad["audits"][0]["rank1_check"]=0;break;
                case 18:bad["audits"][0]["disk_count"]=1499;break;
                case 19:bad["repeats"].erase(7);break;
                case 20:first["ready_ms"]=17.25;break;
                case 21:first["extra"]=true;break;
                case 22:first["boot_swap_pages"]=-1;break;
            }
            rejects([&]{(void)upload::validate(bad);});
        }
    });
}
