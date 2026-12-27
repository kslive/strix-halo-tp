#include "stream.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    require(argc==3,"usage: measure PORT MODEL < requests.jsonl");
    auto port=parse_port(argv[1]);validate_model(argv[2]);
    bool valid=true;size_t rows=0;
    Text line;std::array<char,65536> buf;
    auto handle=[&]{
        if(trim(line).empty())return;
        auto spec=parse_json(line);auto r=request(spec,port,argv[2]);
        auto row=r.stream.summarize(spec,r.seconds);valid&=row.at("valid").get<bool>();
        std::cout<<row.dump()<<std::endl;require(std::cout.good(),"failed to write report");++rows;
    };
    for(;;){
        auto n=::read(STDIN_FILENO,buf.data(),buf.size());
        if(n<0&&errno==EINTR)continue;
        syscheck(n>=0,"read input");
        if(!n)break;
        View data(buf.data(),n);
        while(!data.empty()){
            auto i=data.find('\n');line+=data.substr(0,i);
            require(line.size()<(36u<<20),"input line too long");
            if(i==View::npos)break;
            handle();line.clear();data.remove_prefix(i+1);
        }
    }
    handle();require(rows&&valid,"empty run or failed check");
});}
