#include "forward.hpp"
namespace station {
Json Job::info()const{
    return {{"id",id},{"model",name},{"age_seconds",std::round(100*elapsed(at))/100}};
}
void Job::note(View what,View suffix)const{
    log("ticket="+id+" model="+name+" event="+Text(what)+" elapsed_ms="+
        std::to_string(std::chrono::duration_cast<Delay>(now()-at).count())+Text(suffix));
}
Delivery::Delivery(int client,const Job& record,Delay gap,Delay interval):
    fd(client),job(record),io(gap),ping(interval){
    if(ping>0ms)pulse=std::thread([this]{beat();});
}
void Delivery::stop(){
    {std::lock_guard lock(mutex);closed=true;}
    cv.notify_all();if(pulse.joinable())pulse.join();
}
Delivery::~Delivery(){stop();}
void Delivery::check()const{
    if(lost||readable(fd))throw Fault::gone();
}
void Delivery::write(View data){
    try{send_all(fd,data,now()+io);}catch(...){lost=true;throw Fault::gone();}
}
void Delivery::start(const Reply& info){
    auto head=response_head(info,job.id,{});
    started=true;write(head);
}
void Delivery::chunk(View data){
    if(data.empty())return;
    std::array<char,2*sizeof(size_t)> size{};
    auto [end,ec]=std::to_chars(size.data(),size.data()+size.size(),data.size(),16);
    require(ec==std::errc{},"invalid chunk length");
    buffer.assign(size.data(),end);buffer+="\r\n";buffer+=data;buffer+="\r\n";
    write(buffer);last=now();
}
void Delivery::beat(){
    try{
        std::unique_lock lock(mutex);
        while(!cv.wait_for(lock,ping,[&]{return closed;})){
            if(!safe||now()-last<ping)continue;
            check();
            if(!started){start({200,"text/event-stream; charset=utf-8",{}, {}});early=true;}
            chunk(": keepalive\n\n");
        }
    }catch(...){lost=true;}
}
bool Delivery::headers(const Reply& h,bool events){
    std::lock_guard lock(mutex);
    safe=events;if(!started)start(h);
    return early&&!events;
}
void Delivery::send(View data,bool boundary){
    std::lock_guard lock(mutex);
    safe=boundary;payload=true;chunk(data);
}
void Delivery::quiet(){std::lock_guard lock(mutex);safe=false;}
void Delivery::finish(const Fault* fault)noexcept{
    try{
        stop();
        if(lost||(fault&&fault->status==499))return;
        if(!started){
            if(fault)reply(fd,fault->status,Json{{"error",fault->error()}},io,job.id);
            return;
        }
        if(fault){
            // A heartbeat commits HTTP 200. Only before the first payload can we send a typed SSE error.
            // A truncated upstream body must remain incomplete on the downstream connection.
            if(!early||payload)return;
            Json event={{"status",fault->status},{"error",fault->error()}};
            chunk("data: "+event.dump()+"\n\n");
        }
        write("0\r\n\r\n");
    }catch(...){lost=true;}
}
std::optional<double> forward(const Backend& b,Ask ask,View model,View accept,const Job& job,Delivery& out){
    ask.replace_id(model);
    unsigned status=0;
    bool events=false,late=false,overflow=false;
    Events scan;
    Text tail;
    auto header=[&](const Reply& info){
        status=info.status;job.note("backend_headers"," status="+std::to_string(status));
        if(status>=300&&status<400)throw Fault(502,"backend_redirect","Local backend returned a redirect");
        events=status==200&&lower(info.mime).find("text/event-stream")!=Text::npos&&info.encoding.empty();
        late=out.headers(info,events);
        if(late&&status<400)throw Fault(502,"upstream_protocol","Expected an event stream");
    };
    auto body=[&](View bytes){
        if(late){
            if(bytes.size()>(1u<<20)-tail.size())throw Fault::bad();
            tail+=bytes;return;
        }
        if(events){
            auto first=scan.event,visible=scan.output;
            scan.push(bytes);
            if(!first&&scan.event)job.note("first_event");
            if(!visible&&scan.output)job.note("first_output");
        }else if(!overflow){
            if(tail.empty()&&status<300)job.note("first_output");
            if(tail.size()+bytes.size()<=65536)tail+=bytes;else overflow=true;
        }
        out.send(bytes,events&&scan.safe());
    };
    try{
        fetch(b.addr,"/v1/chat/completions",ask.raw,accept,now()+b.request,b.io,{header,body,[&]{out.check();}});
    }catch(const Fault&){throw;}catch(const Timeout&){throw Fault::slow();}catch(...){throw Fault::bad();}
    out.quiet();
    if(late){
        Fault error(status,"upstream_error","Local backend rejected the request");
        try{auto v=parse_json(tail);error.remote=field_or_null(v,"error");}catch(...){}
        throw error;
    }
    if(events&&!scan.done())throw Fault::bad();
    if(status>=300||overflow)return {};
    if(events)return scan.rate;
    try{
        auto root=parse_json(tail);
        auto& rate=field_or_null(field_or_null(root,"timings"),"predicted_per_second");
        if(rate.is_number()){double n=real(rate);if(n>0&&n<1e7)return n;}
    }catch(...){}
    return {};
}
}
