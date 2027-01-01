// SPDX-License-Identifier: MIT
// Included by the shared probe fixture generator.
// Synthetic build identifiers. Three independent files and one one-line
// correction. Every question contains its canonical history, so a failed
// lookup cannot silently change the next request.
struct BuildHistory {
    char project;
    unsigned depth, seed;
    unsigned rows() const { return project=='b'?92U:project=='c'?338U:212U; }
    unsigned limit() const { return project=='b'?9U:project=='c'?8U:project=='x'?5U:14U; }
    Text key(unsigned row) const {
        return Text(project=='b'?"job_":project=='c'?"route_":"module_")+std::to_string(1000+row);
    }
    unsigned index(unsigned turn) const {
        if(turn==0 || (project=='x'&&turn==4))return 9;
        // The salted location varies by data set, independently of the answer.
        unsigned pos=(seed*53+turn*37+17)%(rows()-1);
        return pos>=9?pos+1:pos;
    }
    Text id(unsigned row) const {
        const auto lane=(project=='b'?1U:project=='c'?2U:project=='x'&&row==9?3U:0U);
        const auto token=(u64(seed)*370003+lane*1900001ULL+row*11443ULL)%9000000ULL;
        return std::to_string(1000000+token);
    }
    Text context() const {
        Text s="Read this build file. For each question return only the seven digits of the requested build ID.\n";
        if(project=='c')s+="{\n";
        for(unsigned row=0;row<rows();++row){
            if(project=='b')s+="  "+key(row)+": {build: "+id(row)+", retries: 2}\n";
            else if(project=='c')s+="  \""+key(row)+"\": "+id(row)+(row+1==rows()?"\n":",\n");
            else s+="constexpr unsigned "+key(row)+" = "+id(row)+";\n";
        }
        if(project=='c')s+="}\n";
        return s;
    }
    Text question(unsigned turn) const {
        const Text k=key(index(turn));
        switch((turn+seed)%3){
            case 0:return "Which build ID does "+k+" use?";
            case 1:return "Look up "+k+" in the file. Give only the build ID.";
            default:return "What is the exact build ID for "+k+"?";
        }
    }
    Json history() const {
        require(depth<limit(),"build-history depth exceeded");
        Json v=Json::array();
        for(unsigned i=0;i<=depth;++i){
            if(i)v.push_back({{"role","assistant"},{"content",id(index(i-1))}});
            v.push_back({{"role","user"},{"content",(i?Text{}:context())+question(i)}});
        }
        return v;
    }
};
BuildHistory build_history(View task,unsigned seed){
    require(task.starts_with("build_") && (task.size()==8 || task.size()==9) &&
            View("abcx").find(task[6])!=View::npos && seed>0 && seed<=100000,"bad build lookup");
    const unsigned depth=static_cast<unsigned>(integer(task.substr(7),13));
    const BuildHistory h{task[6],depth,seed};
    require(depth<h.limit() && std::to_string(depth)==task.substr(7),"invalid turn");
    return h;
}
Test build_case(View model,View family,Text task,unsigned seed){
    const auto h=build_history(task,seed);
    auto body=settings(family,false,0);
    body["messages"]=h.history();
    body["model"]=model;
    body["max_tokens"]=35;
    body["temperature"]=0.0;
    body["stream"]=true;
    body["stream_options"]={{"include_usage",true}};
    const auto answer=h.id(h.index(h.depth));
    return {{{"task",task},{"body",body}},h.depth?"followup":"initial",[answer](const Stream& s){
        return s.done&&s.finish=="stop"&&s.calls.empty()&&trim(s.content)==answer;
    }};
}
