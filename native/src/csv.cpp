// Timings have a fixed unquoted ASCII schema. Reject malformed or incomplete sweeps.
#include "lab.hpp"
#include "csv.hpp"
namespace st::lab {
namespace {
double decimal(View text){
    require(!text.empty()&&text.find_first_not_of("0123456789.")==text.npos,"invalid decimal");
    auto point=text.find('.');
    if(point==text.npos)return integer(text);
    auto tail=text.substr(point+1);require(tail.size()<=9,"excessive precision");
    return integer(text.substr(0,point))+integer(tail)/std::pow(10.,tail.size());
}
double timing(const Words& row,size_t start){
    double lo=decimal(row.at(start)),mid=decimal(row.at(start+1)),hi=decimal(row.at(start+2));
    require(0<lo&&lo<=mid&&mid<=hi&&hi<100000,"bad timing quantiles");
    return mid;
}
Text label(const Text& id){
    if(id=="reference"||id=="ref")return "Reference";
    require(id.size()==1&&id[0]>='a'&&id[0]<='h',"unknown variant");
    return "["+Text(1,char('A'+id[0]-'a'))+"]("+id+".patch)";
}
void iq3(View file,const Text& page,std::ostream& out){
    Csv data(file,"series,run,variant,proposals_plus_one,layout,p15_us,median_us,p85_us");
    const std::array<Words,2> order={{
        {"reference","a","c","d","d","c","a","reference"},
        {"reference","e","f","g","h","reference","h","g","f","e","reference"}
    }};
    using Group=std::pair<u64,Text>;
    using Case=std::pair<u64,u64>;
    std::map<Case,std::set<Case>> runs;
    std::map<Group,std::vector<double>> values;
    Words row;
    while(data.next(row)){
        auto series=integer(row[0],2),run=integer(row[1],11);
        require(series&&run&&order.at(series-1).at(run-1)==row[2],"unexpected IQ3 run");
        auto n=integer(row[3]),layout=integer(row[4],6);
        require((n==2||n==3||n==4||n==7)&&runs[{series,run}].emplace(n,layout).second,"invalid or duplicate IQ3 case");
        values[{series,row[2]}].push_back(timing(row,5));
    }
    require(runs.size()==19,"expected 19 IQ3 sweeps");
    for(auto& run:runs)require(run.second.size()==28,"missing IQ3 layout");
    for(auto& [key,v]:values){
        auto line="| "+std::to_string(key.first)+" | "+label(key.second)+" | "+f(mean(v))+" |";
        has(page,line);out<<line<<'\n';
    }
}
Text signed_percent(double x){return (x<0?"-":"+")+f(std::abs(x))+"%";}
void q8(View file,const Text& page,std::ostream& out){
    Csv data(file,"buffers,sequence,kernel,pass,k,m,n,lo_us,median_us,hi_us");
    const Words variants={"ref","a","b","c","d","e","f"};
    using Group=std::tuple<u64,Text,u64>;
    using Shape=std::array<u64,3>;
    std::set<Shape> shapes;
    for(u64 n:{2,3,4,7}){
        for(u64 m:{6144,4096,1024,8192})shapes.insert({4096,m,n});
        shapes.insert({1024,4096,n});
    }
    auto repeats=[](u64 size,View id)->u64{return size==12?7:id=="ref"?5:2;};
    std::map<Group,std::map<Shape,double>> groups;
    std::map<std::pair<u64,u64>,Group> order;
    std::map<Group,double> totals;
    Words row;
    while(data.next(row)){
        u64 size=integer(row[0]),slot=integer(row[1]),pass=integer(row[3]);
        auto& id=row[2];
        require((size==1||size==12)&&slot&&slot<=u64(size==1?17:49)&&pass&&pass<=repeats(size,id)&&
                std::find(variants.begin(),variants.end(),id)!=variants.end(),"unexpected Q8 trial");
        Group key{size,id,pass};
        Shape shape{integer(row[4]),integer(row[5]),integer(row[6])};
        double t=timing(row,7);
        require(order.try_emplace({size,slot},key).first->second==key&&shapes.contains(shape)&&
                groups[key].emplace(shape,t).second,"inconsistent slot or duplicate Q8 shape");
        totals[key]+=t;
    }
    require(groups.size()==66&&order.size()==66,"missing Q8 run");
    for(auto& run:groups)require(run.second.size()==shapes.size(),"missing Q8 shape");
    for(u64 start=1;start<=49;start+=7){
        std::set<Text> seen;
        for(u64 j=0;j<7;j++)seen.insert(std::get<1>(order.at({12,start+j})));
        require(seen.size()==7,"incomplete Q8 rotation");
    }
    std::map<Text,double> single;
    for(u64 size:{1,12}){
        double base=0;
        out<<size<<" buffers\n";
        for(auto& id:variants){
            double score=0;
            for(auto& shape:shapes){
                std::vector<double> times;
                for(u64 i=1;i<=repeats(size,id);i++)times.push_back(groups.at({size,id,i}).at(shape));
                score+=median(times);
            }
            if(id=="ref")base=score;
            double change=gain(base,score);
            out<<id<<"  "<<f(score,1)<<" us  "<<signed_percent(change);
            if(size==1)single[id]=score;
            else{
                std::vector<double> differences;
                for(u64 i=1;i<=7;i++)differences.push_back(gain(totals.at({12,"ref",i}),totals.at({12,id,i})));
                auto [lo,hi]=std::minmax_element(differences.begin(),differences.end());
                out<<"  paired range "<<signed_percent(*lo)<<" ... "<<signed_percent(*hi);
                Text display=id=="ref"?"—":(change<0?"−":"+")+f(std::abs(change))+"%";
                has(page,"| "+label(id)+" | "+f(single.at(id),1)+" | "+f(score,1)+" | "+display+" |");
            }
            out<<'\n';
        }
    }
}
}
void csv_report(View id,View data,const Text& page,std::ostream& out){
    if(id=="iq3-s")iq3(data,page,out);
    else if(id=="q8-0")q8(data,page,out);
    else fail("unknown CSV report");
}
}
