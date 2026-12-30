#include "../../experiments/verified-drafts/requests.hpp"
int main(int argc,char** argv){
    try{
        require(argc>=6,"probe PORT MODEL FAMILY SET TASK...");
        const auto port=parse_port(argv[1]); const Text model=argv[2],family=argv[3];
        const unsigned seed=integer(argv[4],100000);
        Suite suite;
        for(int i=5;i<argc;i++){
            Text task=argv[i];
            auto test=fixed_task(suite,model,family,task,seed);
            if(!port)fail("invalid port");
            Text payload;
            auto resp=request(test.spec,port,model,[&](View bytes){payload+=bytes;});
            auto row=resp.stream.summarize(test.spec,resp.seconds);
            // Inter-event timing is a diagnostic only, never rank it as decode speed.
            row["event_rate"]=row.at("rate");row.erase("rate");
            row["valid"]=test.valid(resp.stream);row["type"]=test.group;
            row["request_hash"]=sha256(test.spec.at("body").dump());
            enrich(row,resp,payload);
            row["decode_rate"]=row.at("server").at("predicted_per_second");
            std::cout<<row.dump()<<std::endl;
        }
    }catch(const std::exception&ex){std::cerr<<"probe failed: "<<ex.what()<<'\n';return 2;}
}
