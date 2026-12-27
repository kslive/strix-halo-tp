#include "backend.hpp"
namespace station {
namespace {
Text route(const Json& value){
    auto s=safe_string(value);
    require(s.starts_with("/")&&!s.starts_with("//")&&s.find_first_not_of("/abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._")==s.npos,
            "invalid backend path");
    return s;
}
}
Backend::Backend(Text name,const Json& v,const Json& cfg):id(std::move(name)){
    require(model_id(id),"profile id");
    addr=endpoint(safe_string(v.at("base_url")));
    hide=equals(v,"hide_until_ready",true);
    if(has(v,"start"))start=arguments(v.at("start"));
    info={{"id",id},{"name",getstr(v,"name",id)},{"object","model"},{"owned_by","local"},{"created",0}};
    for(auto key:{"context_length","max_output_tokens"})if(v.contains(key)){
        auto n=count(v.at(key));require(n,"empty context");info[key]=n;
    }
    if(v.contains("ready_files")){
        auto& set=v.at("ready_files");require(set.is_array(),"expected ready files");
        for(auto& row:set){
            std::optional<u64> size;
            if(row.contains("size"))size=count(row.at("size"));
            files.emplace_back(path_of(row.at("path")),size);
        }
    }
    if(has(v,"ready_max_age")){
        require(files.size()==1,"expected one freshness marker");
        age=deadline(v,"ready_max_age",1s);
    }
    if(has(v,"qualification")){
        auto& q=v.at("qualification");
        verification.emplace(path_of(q.at("marker")),path_of(q.at("selection")));
    }
    auto pattern=safe_string(v.at("upstream_model_pattern"));
    auto flags=std::regex_constants::ECMAScript|std::regex_constants::optimize;
    if(pattern.starts_with("(?i)")){pattern.erase(0,4);flags|=std::regex_constants::icase;}
    require(!pattern.empty()&&pattern.size()<=1024,"profile pattern");
    matcher=std::regex(pattern,flags);
    if(!v.contains("health_path"))health="/health";
    else if(has(v,"health_path"))health=route(v.at("health_path"));
    if(has(v,"idle_path"))idle=route(v.at("idle_path"));
    request=deadline(v,"request_timeout",deadline(cfg,"request_timeout",3600s));
    io=deadline(v,"io_timeout",deadline(cfg,"io_timeout",180s));
    load=deadline(v,"load_timeout",deadline(cfg,"load_timeout",1200s));
}
bool Backend::available()const noexcept{
    try{
        for(auto& [p,n]:files){
            struct stat meta{};
            int result=age ? ::lstat(p.c_str(),&meta) : ::stat(p.c_str(),&meta);
            if(result||!S_ISREG(meta.st_mode)||meta.st_size<0||(n&&u64(meta.st_size)!=*n))return false;
            if(age){
#ifdef __APPLE__
                auto ts=meta.st_mtimespec;
#else
                auto ts=meta.st_mtim;
#endif
                auto seconds=stamp()-ts.tv_sec-ts.tv_nsec/1.e9;
                if(seconds<0||seconds*1000>=age->count())return false;
            }
        }
        if(verification){
            auto& [marker,source]=*verification;
            auto data=read_file(source,4u<<20);auto selected=parse_json(data);
            if(!equals(config(marker),"selection_sha256",sha256(data))||!equals(selected,"outcome","qualified")||
               !equals(selected,"exact",true)||!equals(selected,"model",id))return false;
        }
        return true;
    }catch(...){return false;}
}
std::optional<Text> Backend::active(At until)const{
    if(!health.empty()){
        auto data=probe(addr,health,until);
        if(!data||!data->is_object()||equals(*data,"loaded",false))return {};
        if(data->contains("status")&&(!data->at("status").is_string()||!one_of(getstr(*data,"status"),{"ok","ready","healthy","idle"})))return {};
    }
    auto names=probe(addr,"/v1/models",until);
    if(!names||!has(*names,"data")||!names->at("data").is_array())return {};
    for(auto& row:names->at("data")){
        if(!has(row,"id")||!row.at("id").is_string())continue;
        auto name=getstr(row,"id");
        if(!name.empty()&&name.size()<=1024&&std::regex_match(name,matcher))return name;
    }
    return {};
}
bool drained(View id,View path,const Json& value){
    if(value.is_array()){
        return !value.empty()&&std::all_of(value.begin(),value.end(),[](auto& row){return equals(row,"is_processing",false);});
    }
    if(path=="/v1/status"&&value.contains("data")){
        auto& rows=field_or_null(value,"data");
        if(!rows.is_array()||rows.size()!=1||!equals(rows[0],"id",Text(id)))return false;
        auto& status=field_or_null(field_or_null(rows[0],"loom"),"status");
        if(!equals(status,"phase","idle"))return false;
        for(auto key:{"queued_requests","active_requests","held_requests"})if(!equals(status,key,0))return false;
        return true;
    }
    auto& live=value.contains("live")?value.at("live"):value;
    return equals(live,"state","idle")&&(!live.contains("queued")||equals(live,"queued",0));
}
bool Backend::is_idle(At until)const{
    if(idle.empty())return false;
    auto data=probe(addr,idle,until);
    return data&&drained(id,idle,*data);
}
}
