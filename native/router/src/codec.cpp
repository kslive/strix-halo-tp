// One request per connection. Beast handles framing, including chunk boundaries.
#include "net.hpp"
#include <boost/beast/http.hpp>
#include <boost/beast/core/flat_buffer.hpp>

namespace station {
namespace {
namespace http=boost::beast::http;
namespace asio=boost::asio;
template<class Fields>Text header(const Fields& fields,http::field key,View fallback={}){
    auto it=fields.find(key);
    if(it==fields.end())return Text(fallback);
    auto v=it->value();return Text(v.data(),v.size());
}
void header_value(View value){
    require(value.find_first_of("\r\n")==value.npos&&value.find('\0')==value.npos,"bad HTTP field");
}
template<bool incoming,class Headers,class Body>
void read_http(int fd,size_t max,At until,Delay gap,Headers head,Body body,const std::function<void()>& check={}){
    http::parser<incoming,http::buffer_body> parser;
    parser.header_limit(131072);parser.body_limit(max);parser.eager(false);
    boost::beast::flat_buffer pending(196608);
    auto storage=std::make_unique<char[]>(65536);
    bool started=false,read_more=true;
    auto end=incoming?std::min(until,now()+15s):std::min(until,now()+gap);
    while(!parser.is_done()){
        if(now()>=end)throw Timeout();
        if(read_more||!pending.size()){
            size_t room=std::min<size_t>(32768,pending.max_size()-pending.size());
            require(room,"HTTP headers too large");
            auto buf=pending.prepare(room);
            auto received=receive(fd,buf.data(),buf.size(),end,check);
            if(!received){
                require(started,"unexpected HTTP EOF");
                boost::system::error_code ec;
                parser.put_eof(ec);
                require(!ec&&parser.is_done(),"incomplete HTTP response");break;
            }
            pending.commit(received);
            if(started)end=std::min(until,now()+gap);
        }
        auto& payload=parser.get().body();
        payload.data=storage.get();payload.size=65536;
        boost::system::error_code ec;
        auto used=parser.put(pending.data(),ec);pending.consume(used);
        read_more=ec==http::error::need_more;
        if(ec&&ec!=http::error::need_buffer&&!read_more){
            if(incoming&&ec==http::error::body_limit)throw Fault(413,"request_too_large","Request too large");
            if(incoming&&(ec==http::error::bad_content_length||ec==http::error::bad_transfer_encoding))
                throw Fault(400,"invalid_length","Invalid body length");
            fail("invalid HTTP framing");
        }
        if(!started&&parser.is_header_done()){
            started=true;
            head(parser.get());
            parser.eager(true);
            end=std::min(until,now()+gap);
        }
        if(payload.size<65536){
            require(started,"body before headers");
            body(View(storage.get(),65536-payload.size));
        }
        require(used||read_more||ec==http::error::need_buffer||parser.is_done(),"HTTP parser stalled");
    }
    require(started&&parser.is_done(),"invalid HTTP message");
}
}
Request receive_request(int fd,size_t max,Delay io){
    Request req;
    try{
        read_http<true>(fd,max,now()+std::max(15s, std::chrono::ceil<std::chrono::seconds>(io)),io,[&](auto& h){
            req.method=Text(h.method_string());
            auto url=h.target();req.target=Text(url.data(),url.size());
            require(req.target.starts_with("/")&&!req.target.starts_with("//"),"bad target");
            if(auto i=req.target.find('?');i!=req.target.npos)req.target.resize(i);
            req.accept=header(h,http::field::accept,"*/*");header_value(req.accept);
            require(!h.count(http::field::upgrade)&&h.count(http::field::host)<=1&&
                    h.count(http::field::content_length)<=1&&h.count(http::field::transfer_encoding)<=1,"bad request header");
            if(h.count(http::field::transfer_encoding)&&lower(header(h,http::field::transfer_encoding))!="chunked")
                throw Fault(400,"invalid_length","Invalid body length");
            if(req.method=="POST"&&!h.count(http::field::content_length)&&!h.chunked())
                throw Fault(411,"length_required","Expected a body length");
            if(!h.chunked()&&h.count(http::field::content_length)){
                auto n=integer(header(h,http::field::content_length));
                if(n>max)throw Fault(413,"request_too_large","Request too large");
                req.body.reserve(std::min<size_t>(n,65536));
            }
            if(lower(header(h,http::field::expect))=="100-continue")send_all(fd,"HTTP/1.1 100 Continue\r\n\r\n",now()+io);
        },[&](View bytes){
            if(bytes.size()>max-req.body.size())throw Fault(413,"request_too_large","Request too large");
            req.body+=bytes;
        });
    }catch(const Fault&){throw;}catch(...){throw Fault(400,"invalid_body","Invalid request body");}
    return req;
}
void fetch(const Address& addr,View target,std::optional<View> body,View accept,At end,Delay io,
           const ResponseHooks& hooks,size_t limit){
    auto start_deadline=std::min(now()+io,end);
    auto fd=connect_tcp(addr,start_deadline,hooks.check);
    header_value(target);header_value(accept);
    require(target.starts_with("/")&&target.find(' ')==target.npos,"invalid target");
    Text head=body?"POST ":"GET ";
    head+=target;head+=" HTTP/1.1\r\nHost: "+addr.host()+"\r\nAccept: "+Text(accept)+
        "\r\nAccept-Encoding: identity\r\nConnection: close\r\n";
    if(body)head+="Content-Type: application/json\r\nContent-Length: "+std::to_string(body->size())+"\r\n";
    head+="\r\n";send_all(fd.get(),head,start_deadline);
    if(body)send_all(fd.get(),*body,start_deadline);
    read_http<false>(fd.get(),limit,end,io,[&](auto& response){
        require(response.result_int()>=200,"unexpected provisional response");
        Reply info{response.result_int(),header(response,http::field::content_type,"application/json"),
                   header(response,http::field::content_encoding),header(response,http::field::retry_after)};
        hooks.headers(info);
    },hooks.body,hooks.check);
}
std::optional<Json> probe(const Address& addr,View target,At end){
    try{
        Text data;
        fetch(addr,target,{},"*/*",std::min(now()+1500ms,end),1500ms,
              {[](auto& r){require(r.status==200,"probe failed");},[&](View s){data+=s;},{}},2u<<20);
        return parse_json(data);
    }catch(...){return {};}
}
Text response_head(const Reply& info,View id,std::optional<size_t> size){
    for(auto& value:{info.mime,info.encoding,info.retry})header_value(value);
    header_value(id);
    auto reason=http::obsolete_reason(static_cast<http::status>(info.status));
    Text head="HTTP/1.1 "+std::to_string(info.status)+" "+Text(reason.data(),reason.size())+
        "\r\nContent-Type: "+info.mime+"\r\nCache-Control: no-store\r\nConnection: close\r\n";
    if(!id.empty())head+="X-Request-ID: "+Text(id)+"\r\n";
    if(!info.encoding.empty())head+="Content-Encoding: "+info.encoding+"\r\n";
    if(!info.retry.empty())head+="Retry-After: "+info.retry+"\r\n";
    if(size)head+="Content-Length: "+std::to_string(*size)+"\r\n";
    else head+="Transfer-Encoding: chunked\r\nX-Accel-Buffering: no\r\n";
    return head+"\r\n";
}
void reply(int fd,unsigned status,View mime,View raw,Delay io,View id){
    auto head=response_head({status,Text(mime),{},{}},id,raw.size());
    auto end=now()+io;send_all(fd,head,end);send_all(fd,raw,end);
}
void reply(int fd,unsigned status,const Json& value,Delay io,View id){
    reply(fd,status,"application/json; charset=utf-8",value.dump(),io,id);
}
}
