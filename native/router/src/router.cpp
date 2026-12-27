#include "router.hpp"
namespace station {
Router::Router(const Json& cfg){
    auto& entries=cfg.at("models");
    for(auto& id:keys(entries))models.emplace_back(id,entries.at(id),cfg);
    path=path_of(cfg.at("lock_path"));marker=path.string()+".router-active";
    pending=opt_num(cfg,"max_queue",128);max=opt_num(cfg,"max_body",64u<<20);
    require(!models.empty()&&pending>0&&pending<=512&&max>0&&max<=(256u<<20),"invalid capacity");
    if(has(cfg,"stop"))halt=arguments(cfg.at("stop"));
    queue=deadline(cfg,"queue_timeout",3600s);
    command_timeout=deadline(cfg,"command_timeout",120s);
    settle_timeout=deadline(cfg,"settle_timeout",30s);
    delay=deadline(cfg,"settle_seconds",500ms);
    poll=deadline(cfg,"poll_seconds",250ms);
    write=deadline(cfg,"client_write_timeout",15s);
    ping=deadline(cfg,"sse_keepalive_seconds",10s);
}
const Backend* Router::profile(View name)const{
    for(auto& b:models)if(b.id==name)return &b;
    return nullptr;
}
void Router::mark(View next){std::lock_guard lock(mutex);phase=next;}
bool Router::has_waiters(){std::lock_guard lock(mutex);return !waiting.empty();}
Json Router::catalog()const{
    auto list=Json::array();
    for(auto& b:models){
        bool ready=b.available();if(!ready&&b.hide)continue;
        auto row=b.info;row["available"]=ready;list.push_back(std::move(row));
    }
    return list;
}
void Router::refresh(){
    std::lock_guard lock(mutex);
    if(running||probing||now()<after)return;
    probing=true;
    try{std::thread([self=shared_from_this(),rev=revision]{self->probe_all(rev);}).detach();}
    catch(...){probing=false;}
}
void Router::probe_all(u64 rev){
    auto until=now()+3s;Text found;
    try{
        for(auto& b:models){
            if(b.active(until)){found=b.id;break;}
            if(now()>=until)break;
        }
    }catch(...){}
    std::lock_guard lock(mutex);
    if(revision==rev&&!running){active=found;observation="probe";at=stamp();}
    after=now()+2s;probing=false;
}
Json Router::status(){
    refresh();auto list=catalog();
    std::lock_guard lock(mutex);
    auto queued=Json::array();for(auto& t:waiting)queued.push_back(t.info());
    return {{"active_model",active.empty()?Json(nullptr):Json(active)},
        {"last_active_model",prior.empty()?Json(nullptr):Json(prior)},{"observation",observation},
        {"observed_at",at?Json(at):Json(nullptr)},
        {"last_generation",speeds.contains(active)?speeds.at(active):Json(nullptr)},
        {"last_request_finished_at",finished?Json(finished):Json(nullptr)},{"phase",phase},
        {"running",running?running->info():Json(nullptr)},{"queue",std::move(queued)},{"models",std::move(list)}};
}
void Router::release(const Job& job){
    {
        std::lock_guard lock(mutex);
        std::erase_if(waiting,[&](auto& t){return t.id==job.id;});
        if(running&&running->id==job.id){
            running.reset();finished=stamp();phase=uncertain.empty()?"idle":"recovery_required";
        }
    }
    cv.notify_all();
}
void Router::reserve(const Job& job,const std::function<void()>& check,const std::function<void()>& task){
    auto until=now()+queue;
    {
        std::lock_guard lock(mutex);
        if(waiting.size()>=pending)throw Fault(429,"queue_full","The inference queue is full");
        waiting.push_back(job);
    }
    Final drop([&]{release(job);});
    for(;;){
        if(check)check();
        if(now()>=until)throw Fault(503,"queue_timeout","Timed out in the inference queue");
        std::unique_lock lock(mutex);
        if(!running&&!waiting.empty()&&waiting.front().id==job.id){
            running.emplace(std::move(waiting.front()));waiting.pop_front();++revision;phase="waiting_for_gpu";break;
        }
        cv.wait_until(lock,std::min(until,now()+poll));
    }
    job.note("fifo_acquired");
    auto held=lock_file(path);
    for(;;){
        if(check)check();
        if(now()>=until)throw Fault(503,"gpu_busy","Timed out waiting for the GPU owner");
        if(try_lock(held.get()))break;
        pause_until(until,poll);
    }
    job.note("gpu_acquired");begin(job);
    try{task();}catch(...){end();throw;}
    end();
}
void Router::command(const Words& args,Delay limit){
    try{require(limit>0ms,"empty timeout");execute(args,std::min(command_timeout,limit));}
    catch(...){throw Fault(503,"model_command_failed","Local model management command failed");}
}
void Router::stop(){
    mark("recovering");
    if(halt.empty())throw Fault(503,"backend_not_idle","Cannot confirm previous model has stopped");
    command(halt,command_timeout);
    std::lock_guard lock(mutex);uncertain.clear();active.clear();
}
void Router::settle(const Backend& b,bool complete){
    mark("settling");auto until=now()+settle_timeout;
    auto clear=[&]{std::lock_guard lock(mutex);uncertain.clear();};
    if(complete&&!b.idle.empty()&&b.is_idle(until)){clear();return;}
    pause_until(until,delay);
    if(complete&&b.idle.empty()){clear();return;}
    while(!b.idle.empty()&&now()<until){
        if(b.is_idle(until)){clear();return;}
        pause_until(until,poll);
    }
    {std::lock_guard lock(mutex);uncertain=b.id;}
    stop();
}
void Router::begin(const Job& job){
    std::optional<Text> previous;
    struct stat s{};
    if(!::lstat(marker.c_str(),&s))previous=Text(trim(owned(marker,512)));
    else{
        syscheck(errno==ENOENT,"check marker");
        std::lock_guard lock(mutex);if(!uncertain.empty())previous=uncertain;
    }
    if(previous){
        if(auto b=profile(*previous))settle(*b,false);else stop();
    }
    atomic_file(marker,job.name+"\n");
}
void Router::end(){
    std::lock_guard lock(mutex);
    if(uncertain.empty())syscheck(!::unlink(marker.c_str()),"remove marker");
}
Text Router::activate(const Backend& b,const std::function<void()>& check){
    mark("checking_model");if(!b.available())throw Fault::unavailable();
    auto until=now()+b.load;
    auto model=b.active(until);
    if(!model){
        if(check)check();
        if(b.start.empty())throw Fault(503,"model_offline","Start the configured engine first");
        {std::lock_guard lock(mutex);phase="switching";active.clear();}
        try{
            command(b.start,remaining(until));
            while(now()<until){
                if((model=b.active(until)))break;
                if(check)check();
                pause_until(until,poll);
            }
            if(!model)throw Fault(503,"model_load_timeout","The requested local model did not become ready");
        }catch(...){
            {std::lock_guard lock(mutex);uncertain=b.id;}
            if(!halt.empty())stop();
            throw;
        }
    }
    {std::lock_guard lock(mutex);prior=active=b.id;observation="request";at=stamp();}
    if(check)check();
    return *model;
}
void Router::transaction(const Backend& b,const Job& job,Delivery& out,Ask ask,View accept){
    auto name=activate(b,[&]{out.check();});
    mark("generating");job.note("forwarding");
    try{
        auto rate=forward(b,std::move(ask),name,accept,job,out);
        std::lock_guard lock(mutex);speeds.erase(b.id);
        if(rate)speeds[b.id]={{"model",b.id},{"tok_s",*rate},{"time",stamp()},{"source","backend_timings"}};
    }catch(const Fault& f){settle(b,f.code=="upstream_error");throw;}
    catch(...){settle(b,false);throw;}
    settle(b,true);
}
void Router::route(int fd){
    auto arrived=now();
    Request req;std::optional<Ask> ask;
    const Backend* b=nullptr;
    try{
        req=receive_request(fd,max,write);
        if(req.method=="GET"){
            if(req.target=="/health")return reply(fd,200,Json{{"status","ok"}},write);
            if(req.target=="/status")return reply(fd,200,status(),write);
            if(req.target=="/v1/models")return reply(fd,200,Json{{"object","list"},{"data",catalog()}},write);
        }
        if(req.method!="POST"||req.target!="/v1/chat/completions")
            throw Fault(404,"not_found","Unknown endpoint");
        ask.emplace(std::move(req.body));
        b=profile(ask->id);
        if(!b)throw Fault(404,"model_not_found","Unknown local model");
        if(!b->available())throw Fault::unavailable();
    }catch(const Fault& f){return reply(fd,f.status,Json{{"error",f.error()}},write);}
    Job job(b->id,arrived);job.note("queued");
    Delivery out(fd,job,write,ask->stream?ping:0ms);
    std::optional<Fault> error;
    try{
        reserve(job,[&]{out.check();},[&]{transaction(*b,job,out,std::move(*ask),req.accept);});
    }catch(const Fault& f){error=f;}catch(...){error=Fault::bad();}
    if(error&&error->status!=499)job.note("error"," status="+std::to_string(error->status)+" code="+error->code);
    bool gone=error&&error->status==499;
    if(!gone)try{out.check();}catch(...){gone=true;}
    out.finish(error?&*error:nullptr);
    job.note("finished",gone?" disconnected=true":" disconnected=false");
}
}
