// SPDX-License-Identifier: MIT
#include "../../experiments/verified-drafts/compare.hpp"
#include "../../experiments/verified-drafts/compare_svg.hpp"

int main(int argc,char** argv){
    using namespace st;
    try{
        if(argc==2&&View(argv[1])=="--help"){
            std::cout<<"compare-runs MODEL SET1 SET2 A1.jsonl B1.jsonl B2.jsonl A2.jsonl [--sampling] [--svg FILE] [--ru] [--phone]\n"
                     <<"compare-runs --archive FILE.json [--svg FILE] [--ru] [--phone]\n"
                     <<"Use the draft-probe study list for set 1 and mirror for set 2.\n"
                     <<"For paired-probe use --sampling with sdk.txt and sdkback.txt.\n";
            return 0;
        }
        Args args({argv+1,argv+argc},{"--svg","--archive"},{"--ru","--phone","--sampling"});
        const bool sampling=args.has("--sampling");
        const auto& in=args.positional;
        Json report;
        if(args.has("--archive")){
            require(in.empty()&&!sampling,"--archive infers the series and takes no run logs");
            report=compare::archive(json(args.need("--archive")));
        }else{
            require(in.size()==7,"run compare-runs --help for the file order");
            const auto first=integer(in[1],100000),second=integer(in[2],100000);
            compare::Logs rows;
            std::set<fs::path> physical;
            for(size_t i=0;i<4;++i){
                const auto file=fs::canonical(in[i+3]);
                for(const auto& previous:physical)
                    require(!fs::equivalent(previous,file),"a run log was used twice");
                physical.insert(file);
                rows[i]=compare::load(file,sampling);
            }
            report=compare::compare(in[0],first,second,rows,sampling);
        }
        std::cout<<report.dump(2)<<'\n';
        if(!report.at("paired").get<bool>())return 3;
        if(args.has("--svg"))
            write_new(args.need("--svg"),compare::chart(report,args.has("--ru"),args.has("--phone")));
        return 0;
    }catch(const std::exception& e){std::cerr<<"compare-runs: "<<e.what()<<'\n';return 2;}
}
