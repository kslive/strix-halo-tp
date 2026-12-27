#include "routes.hpp"
using namespace st;
int main(){return command([]{
    auto s=routes::published();
    require(s.all.wins==9&&s.code.wins==2&&s.prose.wins==7,"wrong wins");
    require(fixed(median(s.all.samples[0].rates),2)=="39.55"&&fixed(median(s.all.samples[1].rates),2)=="39.41","wrong medians");
    require(fixed(s.lower,4)=="-3.1562"&&fixed(s.upper,4)=="1.2821"&&fixed(s.p,4)=="0.8203","wrong interval");
    auto data=json(root()/"experiments/stream-languages/router-pair.json");
    auto bad=[&](auto change){
        auto copy=data;change(copy["rows"]);rejects([&]{routes::analyze(copy);});
    };
    bad([](Json& a){a.erase(a.begin());});
    bad([](Json& a){std::swap(a[8],a[9]);});
    bad([](Json& a){a[24]["pass"]=1;});
    bad([](Json& a){a[22]["matched"]=false;});
    bad([](Json& a){a[39]["tokens"]=319;});
    bad([](Json& a){a[11]["rate"]=900;});
    bad([](Json& a){a[19]["chars"]=1;});
    bad([](Json& a){a[18]["last"]=a[18]["first"];});
    auto second=data.at("rows");
    for(size_t i=0;i<second.size();i+=2){
        std::swap(second[i],second[i+1]);
        for(auto j:{i,i+1}){second[j]["block"]=2;data["rows"].push_back(second[j]);}
    }
    auto two=routes::analyze(data);
    require(two.all.wins==18&&two.all.changes.size()==40&&std::abs(s.lower-two.lower)<1e-8,"repeat resampling");
});}
