#include "launch.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    if(argc==2&&View(argv[1])=="--help"){
        std::cout<<"launch MODEL ROLE --root DATA --rail DEVICE [--build PATH] [--rocm PATH] [--run]\n"
            "Branch snapshots (DeepSeek or Muse with stride-draft)  --branch-cache off|1  (GiB per rank, same on both)\n"
            "Flash snapshots (flash-q2 with line6, flash-q4 with width-fixed)  --branch-cache off|2  (GiB per rank, same on both)\n"
            "Read-ahead trials  --read-ahead NAME (see experiments/read-ahead/profiles.json)\n"
            "GLM 5.4  --glm54-set iq1-m|loop-iq2  --glm54-mode base|mask|join|range  --glm54-draft 0..7  --glm54-upload serial|paired|original\n"
            "GLM 5.4  --glm54-context N  --glm54-kv q8_0|f16  --glm54-ubatch 128|256|512|1024|2048  --glm54-cache 0|512|1024|2048\n"
            "GLM 5.4 HTTP only  --glm54-edit off|lookup|remap|remap-audit|growing|growing-audit|sampled|sampled-audit|sampled-fields|sampled-fields-audit\n"
            "GLM 5.4 RPC only   --glm54-routes off|group|twins\n"
            "GLM 5.4 all roles  --glm54-wire default|f32  --glm54-exchange default|chunk|frames|verify  --glm54-tiles off|routed|wide\n"
            "DeepSeek options: --read-slice 0|1 --context 32768|131072|1048576 --no-draft\n"
            "DeepSeek trials  --ds-width 0..5  --ds-join off|dual|fast|both|pin|all  --ds-profile\n"
            "DeepSeek exchanges  --ds-ahead 0..9  or  --ds-overlap 0..9  or  --ds-split 0..4  or  --ds-draw 0..2\n"
            "DeepSeek variants  --ds-batch 0..4 | --ds-mass 0..7 | --ds-books 0..3 | --ds-vocab 0..4 | --ds-mid 0..5 | --ds-split-ahead 0..4  (add --ds-ahead 4 --ds-width 2)\n"
            "DeepSeek kernels  --ds-dense 0..2  --ds-experts 0..2\n"
            "Qwen4 RX4: --policy 0|1|3|4|6. See docs/RUN.md and the individual experiments.\n";
        return;
    }
    Launch plan({argv+1,argv+argc},false);
    if(plan.args.has("--run"))plan.exec();
    std::cout<<plan.preview()<<'\n';
});}
