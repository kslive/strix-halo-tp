// SPDX-License-Identifier: MIT
#include "../../experiments/decoding-loops/diagnostics.hpp"
using namespace st::cycle;
int main(int argc,char** argv){
    try{
        if(argc==2&&View(argv[1])=="--check"){check();return 0;}
        if(argc==3&&View(argv[1])=="--report"){print(json(argv[2]));return 0;}
        if(argc==4&&View(argv[1])=="--compare"){
            const auto result=paired_loops(json(argv[2]),json(argv[3]));
            std::cout<<result.dump(2)<<std::endl;
            return 0;
        }
        if(argc==7&&View(argv[1])=="--series"){
            const auto port=parse_port(argv[2]);
            const Text model=argv[3],family=argv[4],suite=argv[6];
            const unsigned seed=integer(argv[5],100000);
            require(port>0&&seed>0&&one_of(suite,{"loops","loopmini","loopfix","loopref","loopcarry","loopagain","loopbrief","loopdaily","loopcode"}),
                    "invalid series");
            require((model=="glm-pair" && family=="glm")||(model=="glm54-pair" && family=="glm54"),"invalid model");
            std::istringstream input(read_file(root()/"experiments/decoding-loops"/(suite+".txt")));
            Text key;
            require((input>>key)&&key=="G_warm","missing warmup");
            (void)run(port,model,family,key,seed);
            Json samples=Json::array();
            while(input>>key)samples.push_back(run(port,model,family,key,seed));
            Json doc={{"family",family},{"alias",model},{"suite",suite},{"seed",seed},{"samples",samples}};
            (void)verify(doc);
            std::cout<<doc.dump(2)<<'\n';
            return 0;
        }
        require(argc>=6,"probe PORT MODEL FAMILY SET TASK...");
        const auto port=parse_port(argv[1]);require(port>0,"invalid port");
        const auto seed=integer(argv[4],100000);
        for(int i=5;i<argc;++i)std::cout<<run(port,argv[2],argv[3],argv[i],seed).dump()<<std::endl;
    }catch(const std::exception& error){std::cerr<<"incomplete probe: "<<error.what()<<"\n";return 2;}
}
