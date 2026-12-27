#include "launch.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    if(argc==2&&View(argv[1])=="--help"){
        std::cout<<"launch MODEL ROLE --root DATA --rail DEVICE [--build PATH] [--rocm PATH] [--run]\n"
            "DeepSeek options: --read-slice 0|1 --context 32768|131072|1048576 --no-draft\n"
            "DeepSeek trials  --ds-width 0..5  --ds-join off|dual|fast|both|pin|all  --ds-profile\n"
            "DeepSeek kernels  --ds-dense 0..2  --ds-experts 0..2\n"
            "Qwen4 RX4: --policy 0|1|3|4|6. See docs/RUN.md and the individual experiments.\n";
        return;
    }
    Launch plan({argv+1,argv+argc},false);
    if(plan.args.has("--run"))plan.exec();
    std::cout<<plan.preview()<<'\n';
});}
