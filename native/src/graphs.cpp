#include "lab.hpp"
#include "csv.hpp"
namespace st::lab {
namespace {
struct Trace{
    u64 built=0,verify=0;
    std::array<std::vector<double>,7> changed;
    void append(u64 width,bool change,const Words& row,size_t index){
        auto us=integer(row.at(index+1));
        require(us&&integer(row.at(index)),"zero step duration");
        verify=add(verify,us);
        built+=integer(row.at(index+2),1);
        if(change)changed.at(width).push_back(us/1000.);
    }
};
void trace_steps(View raw,std::ostream& out){
    Csv data(raw,"request,step,proposed,checked,accepted,shared_draft_us,shared_verify_us,shared_rebuilt,separate_draft_us,separate_verify_us,separate_rebuilt");
    Trace shared,separate;
    u64 request=0,step=0,previous=0,n=0;
    bool truncated=false;
    Words row;
    while(data.next(row)){
        auto next=integer(row[0],10),proposed=integer(row[2],6),width=integer(row[3],proposed);
        integer(row[4],width);
        require(next&&width,"empty request or verification");
        if(next!=request){
            require(next==request+1,"missing request");
            request=next;step=0;truncated=false;
        }
        require(!truncated&&integer(row[1])==step+1,"non-terminal truncation or bad step");
        shared.append(width,step&&previous!=width,row,5);
        separate.append(width,step&&previous!=width,row,8);
        ++step;++n;previous=width;truncated=width!=proposed;
    }
    require(request==10&&n==1251,"incomplete trace");
    out<<"Shared rebuilds "<<shared.built<<"/"<<n<<", "<<f(shared.verify/1e6,3)<<" s\n"
       <<"Per-width rebuilds "<<separate.built<<"/"<<n<<", "<<f(separate.verify/1e6,3)<<" s\n"
       <<"New width   transitions   verification after a change, ms (shared / per-width)\n";
    for(size_t w=1;w<=6;++w){
        out<<w<<"  "<<shared.changed[w].size()<<"  "<<f(median(shared.changed[w]),3)
           <<" / "<<f(median(separate.changed[w]),3)<<'\n';
    }
}
Measurements graph_group(View name,const Json& rows,const Words& tasks,std::ostream& out){
    auto m=checked(rows,tasks,320);
    for(auto& row:rows){
        Sample s(row);
        require(s.first>0&&s.first==number(row,"visible")&&!num(row,"reason_chars")&&num(row,"chars")&&
                std::abs(319/s.interval()-s.rate)<.0001,"invalid graph sample");
    }
    out<<name<<"  median "<<f(m.central(),3)<<"  pooled "<<f(m.pooled(),3)
       <<"  median first token "<<f(m.first_ms()/1000,3)<<" s\n";
    return m;
}
}
void dflash(const Json& data,const Json& original,View steps,std::ostream& out){
    auto tasks=keys(Suite{}.prompts.at("fixed"));
    auto& a=data.at("shared");auto& b=data.at("separate");
    require(original.is_array()&&original.size()>=10,"missing baseline");
    Json ref=Json::array();
    size_t wins=0;
    for(size_t i=0;i<10;i++){
        ref.push_back(original.at(i));
        for(auto key:{"prompt","cache","chars"})
            require(a.at(i).at(key)==b.at(i).at(key),"different input or answer length");
        wins+=number(a.at(i),"rate")<number(b.at(i),"rate");
    }
    graph_group("fixed-3, first pass",ref,tasks,out);
    auto shared=graph_group("shared",a,tasks,out);
    auto separate=graph_group("per-width",b,tasks,out);
    out<<"Median change "<<f(gain(shared.central(),separate.central()))<<"%, faster on "<<wins<<"/10 requests\n";
    trace_steps(steps,out);
}

void mini_graphs(const Json& data,std::ostream& out){
    auto tasks=keys(Suite{}.prompts.at("fixed"));
    require(data.is_object()&&data.size()==4,"expected four MiniMax configurations");
    auto& ref=data.at("shared");
    std::map<Text,double> pooled;
    for(Text name:{"original","shared","per-width","standard"}){
        bool traced=one_of(name,{"shared","per-width"});
        auto& rows=data.at(name);
        require(labels(rows)==tasks,"bad graph order");
        u64 accepted=0,proposed=0,same=0,wins=0,builds=0,steps=0;
        std::vector<double> rates;
        double seconds=0;
        for(size_t i=0;i<rows.size();++i){
            auto& row=rows.at(i);auto& base=ref.at(i);
            u64 a=num(row,"accepted"),p=num(row,"proposed");
            auto first=number(row,"first"),t=number(row,"last")-first;
            require(a<=p&&a<=319&&num(row,"tokens")==320&&first>0&&t>0,"bad graph timing or count");
            accepted=add(accepted,a);proposed=add(proposed,p);same+=flag(row,"same");
            wins+=t<number(base,"last")-number(base,"first");
            seconds+=t;rates.push_back(319/t);
            if(traced){
                auto widths=str(row.at("widths")),bits=str(row.at("rebuilds"));
                require(widths.size()==319-a&&bits.size()==widths.size()&&widths.find_first_not_of("12345")==Text::npos&&
                        bits.find_first_not_of("01")==Text::npos,"bad trace length or value");
                for(auto key:{"widths","accepted","proposed"})require(row.at(key)==base.at(key),"different draft route");
                builds+=std::count(bits.begin(),bits.end(),'1');steps+=bits.size();
            }
        }
        pooled[name]=3190/seconds;
        out<<name<<"  median "<<f(median(rates))<<"  pooled "<<f(pooled.at(name))
           <<"  first "<<f(median(field(rows,"first")),3)<<" s  accepted "<<accepted<<"/"<<proposed
           <<"  matched original "<<same<<"/10  faster than shared "<<wins<<"/10";
        if(traced)out<<"  rebuilt "<<builds<<"/"<<steps;
        out<<'\n';
    }
    for(Text name:{"shared","standard"})
        out<<"Per-width change from "<<name<<"  "<<f(gain(pooled.at(name),pooled.at("per-width")))<<"%\n";
}
}
