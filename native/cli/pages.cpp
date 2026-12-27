#include "pages.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    require(argc==1||(argc==2&&one_of(argv[1],{"--check","--write"})),"usage: pages [--check|--write]");
    pages::publish(argc==2&&View(argv[1])=="--write");
});}
