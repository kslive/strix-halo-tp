#include "launch.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    if(argc==2&&View(argv[1])=="--help"){
        std::cout<<"launch MODEL ROLE --root DATA --rail DEVICE [--build PATH] [--rocm PATH] [--run]\n"
            "Read-ahead trials  --read-ahead NAME (see experiments/read-ahead/profiles.json)\n"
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
