// Locate the single root model token. Preserve all unrelated bytes, even tool arguments.
#include "ask.hpp"
namespace station {
namespace {
struct Reader{
    View bytes;size_t i=0;
    char current()const{return i<bytes.size()?bytes[i]:0;}
    void ws(){while(i<bytes.size()&&View(" \t\r\n").find(bytes[i])!=View::npos)++i;}
    bool take(char c){if(current()!=c)return false;++i;return true;}
    void expect(char c){require(take(c),"unexpected JSON token");}
    bool digit()const{return current()>='0'&&current()<='9';}
    void digits(){require(digit(),"expected digits");while(digit())++i;}
    void numeric(){
        take('-');if(!take('0'))digits();
        if(take('.'))digits();
        if(take('e')||take('E')){if(!take('+'))take('-');digits();}
    }
    void utf8(unsigned char lead){
        require(lead>=0xc2&&lead<=0xf4,"invalid UTF-8");
        size_t continuation=lead<0xe0?1:lead<0xf0?2:3;
        auto b=static_cast<unsigned char>(current());
        require((lead!=0xe0||b>=0xa0)&&(lead!=0xed||b<0xa0)&&(lead!=0xf0||b>=0x90)&&(lead!=0xf4||b<0x90),
                "invalid UTF-8 sequence");
        while(continuation--){
            require((static_cast<unsigned char>(current())&0xc0)==0x80,"invalid UTF-8 tail");++i;
        }
    }
    View string(){
        auto start=i;expect('"');
        while(!take('"')){
            auto c=static_cast<unsigned char>(current());
            require(c>=0x20,"control in string or incomplete string");++i;
            if(c=='\\'){
                if(take('u')){
                    for(int j=0;j<4;j++){
                        require(std::isxdigit(static_cast<unsigned char>(current())),"incomplete escape");++i;
                    }
                }else{require(View("\"\\/bfnrt").find(current())!=View::npos,"bad escape");++i;}
            }else if(c>=128)utf8(c);
        }
        return bytes.substr(start,i-start);
    }
    void value(unsigned depth){
        require(depth<=128,"nested JSON limit");
        if(current()=='"'){string();return;}
        if(current()=='-'||digit()){numeric();return;}
        if(current()=='['||current()=='{'){
            bool obj=current()=='{';char close=obj?'}':']';++i;ws();
            if(take(close))return;
            do{
                ws();if(obj){string();ws();expect(':');ws();}
                value(depth+1);ws();
            }while(take(','));
            expect(close);return;
        }
        for(View literal:{"true","false","null"}){
            if(bytes.substr(i).starts_with(literal)){i+=literal.size();return;}
        }
        fail("bad primitive");
    }
};
}
Ask::Ask(Text body):raw(std::move(body)){
    try{
        Reader cursor{raw};
        bool have_model=false,have_stream=false;
        cursor.ws();cursor.expect('{');cursor.ws();
        do{
            cursor.ws();auto key=str(parse_json(cursor.string()));
            cursor.ws();cursor.expect(':');cursor.ws();
            auto begin=cursor.i;
            cursor.value(1);
            if(key=="model"){
                require(!have_model,"duplicate model");have_model=true;
                start=begin;end=cursor.i;
            }else if(key=="stream"){
                require(!have_stream,"duplicate stream");have_stream=true;
                stream=View(raw).substr(begin,cursor.i-begin)=="true";
            }
            cursor.ws();
        }while(cursor.take(','));
        cursor.expect('}');cursor.ws();
        require(have_model&&cursor.i==raw.size(),"missing model or trailing data");
    }catch(...){throw Fault(400,"invalid_json","Expected a JSON body with a model ID");}
    try{id=safe_string(parse_json(View(raw).substr(start,end-start)));}
    catch(...){throw Fault(400,"invalid_model","Expected a model ID");}
}
void Ask::replace_id(View name){
    if(name==id)return;
    auto quoted=Json(Text(name)).dump();
    raw.replace(start,end-start,quoted);
    id=name;end=start+quoted.size();
}
}
