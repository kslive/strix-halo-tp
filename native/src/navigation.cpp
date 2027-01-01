// Check the local Markdown and HTML destinations used in the public guides.
#include "pages.hpp"
#include "stream.hpp"
namespace st::pages {
Words targets(View line){
    Words v;
    for(View open:{"](","href=\"","src=\"","srcset=\""}){
        size_t pos=0;
        while((pos=line.find(open,pos))!=line.npos){
            pos+=open.size();
            auto end=line.find(open=="]("?')':'"',pos);if(end==line.npos)break;
            auto dest=line.substr(pos,end-pos);
            if(!dest.empty()&&dest.find_first_of(" \n\t\r")==View::npos)v.emplace_back(dest);
        }
    }
    return v;
}
namespace {
void scan(const fs::path& dir,std::set<fs::path>& docs){
    for(auto& d:fs::directory_iterator(dir)){
        auto file=d.path();auto name=file.filename().string();
        if(d.is_symlink())continue;
        if(d.is_regular_file()&&file.extension()==".md")docs.insert(file);
        else if(d.is_directory()&&!one_of(name,{"target","node_modules",".git","work","build","out"})&&
                (dir!=root()||one_of(name,{"bench","docs","engines","experiments","models","native","tools"})))scan(file,docs);
    }
}
Text slug(View s){
    while(s.starts_with('#'))s.remove_prefix(1);
    Text value;
    // GitHub also lowercases Cyrillic headings in the Russian guides.
    s=trim(s);
    for(size_t i=0;i<s.size();++i){
        auto c=static_cast<unsigned char>(s[i]);
        if(c==0xd0&&i+1<s.size()){
            auto next=static_cast<unsigned char>(s[i+1]);
            if(next==0x81||(next>=0x90&&next<=0xaf)){
                const auto lower=next==0x81?0x451:0x430+(next-0x90);
                value+=static_cast<char>(0xc0|(lower>>6));
                value+=static_cast<char>(0x80|(lower&0x3f));
                ++i;
                continue;
            }
        }
        if(c==' ')value+='-';
        else if(c>='A'&&c<='Z')value+=c+32;
        else if((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c>=128)value+=c;
    }
    return value;
}
bool fragment(const fs::path& file,View name){
    std::ifstream input(file);require(input.good(),"missing linked file");
    u64 line=0;
    if(name.starts_with('L')&&name.size()>1&&name.substr(1).find_first_not_of("0123456789")==View::npos)line=integer(name.substr(1));
    Text s;u64 i=0;
    while(std::getline(input,s)){
        if(++i==line||(!line&&s.starts_with('#')&&slug(s)==name))return true;
    }
    return false;
}
}
// A missing divider cell turns a whole GFM table into unformatted text.
// All the repository's tables use leading and trailing pipes.
void check_table(View line,size_t& columns){
    if(!line.starts_with('|') || !line.ends_with('|')){
        columns=0;
        return;
    }
    size_t pipes=0;
    bool escaped=false;
    for(char c:line){
        if(!escaped && c=='|')++pipes;
        escaped=c=='\\' && !escaped;
    }
    require(pipes>=2 && (!columns || pipes-1==columns),"inconsistent Markdown table width");
    columns=pipes-1;
}
void check_links(){
    std::set<fs::path> docs;scan(root(),docs);
    int links=0,anchors=0;
    for(auto& source:docs){
        std::ifstream input(source);require(input.good(),"missing guide");Text line;bool fence=false;
        size_t columns=0,number=0;
        while(std::getline(input,line)){
            ++number;
            View v=trim(line);
            if(v.starts_with("~~~")||v.starts_with("\x60\x60\x60")){fence=!fence;columns=0;continue;}
            if(fence)continue;
            try{check_table(v,columns);}
            catch(const std::exception& e){
                fail(source.lexically_relative(root()).string()+":"+std::to_string(number)+" "+e.what());
            }
            for(auto& dest:targets(line)){
                if(dest.starts_with("https://")||dest.starts_with("http://"))continue;
                auto hash=dest.find('#');auto name=dest.substr(0,hash);
                auto error="broken link in "+source.lexically_relative(root()).string()+" to "+dest;
                require(!fs::path(name).is_absolute(),error);
                std::error_code ec;
                auto file=name.empty()?source:fs::canonical(source.parent_path()/name,ec);
                require(!ec&&file.string().starts_with(root().string()+"/"),error);++links;
                if(hash==Text::npos||hash+1==dest.size())continue;
                if(fs::is_directory(file))file/="README.md";
                require(fs::is_regular_file(fs::symlink_status(file))&&fragment(file,View(dest).substr(hash+1)),error);
                ++anchors;
            }
        }
        require(!fence,"unclosed code fence in "+source.filename().string());
    }
    require(docs.size()>=25&&links>=100&&anchors,"incomplete documentation set");
    std::cout<<docs.size()<<" guides · "<<links<<" local links · "<<anchors<<" anchors\n";
}
}
