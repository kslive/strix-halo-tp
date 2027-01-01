// SPDX-License-Identifier: MIT
// Additional evaluation only. The engine receives the prompt, never this generator.
#include <array>
#include <string>
#include <utility>
namespace independent_changes {
using std::string;
inline std::pair<string,string> sample(string key,unsigned seed,unsigned rows){
    if(!rows||rows>60)return {};
    string src,dst;
    if(key=="routing")src="In the C# route declarations rename pool.TryAdd to pool.Attach and set its named argument enabled to true. Preserve every sandbox operation.";
    else if(key=="rust")src="Update each Rust assertion. Change only the .source() accessor after the index to .origin(). Keep the expected strings, including .source().";
    else if(key=="units")src="В строках с источником live замени поле unit на symbol и его значение ms на msec. Не меняй строки из архива, имена каналов и значения desc.";
    else if(key=="scope")src="In this C++ fragment remove .staging from registry.staging.find, and only before the comment that starts the compatibility section. Preserve the comment and everything from there onward.";
    else if(key=="export")src="В файле экспорта замени только финальное значение колонки статуса с queued на pending. Первую колонку, данные в кавычках, переносы строк и порядок сохрани как есть.";
    else if(key=="mounts")src="For each nginx proxy_pass to the blue upstream, switch blue to green and append /current just before the terminating semicolon. Preserve all directives that point to gray.";
    else return {};
    src+=key=="units"||key=="export"?" Верни полное содержимое после правки без пояснений и без оформления Markdown, сохраняя исходные пробелы.\n\n":
        " Return the complete edited fragment as plain text with no explanation and no Markdown. Keep all other spaces and characters unchanged.\n\n";
    constexpr std::array<const char*,8> color{"poppy","lime","ink","oak","sand","frost","topaz","leaf"};
    auto state=seed+129717u;
    auto rand=[&](){state=state*1664525u+1013904223u;return state;};
    for(unsigned i=0;i<rows;++i){
        auto x=std::to_string(10000u+rand()%90000u);
        auto y=std::to_string(12u+rand()%353u);
        string c=color[(rand()>>20)%color.size()];
        bool keep=rand()%17u<5u;
        auto line=[&](bool after)->string{
            bool active=after&&!keep;
            if(key=="routing")
                return string(keep?"sandbox":"pool")+"."+(active?"Attach":"TryAdd")+"(\"tag-"+x+"\", "+c+y+", enabled: "+(active?"true":"false")+");";
            if(key=="rust")
                return "assert_eq!(view["+y+"]."+(after?"origin":"source")+"(), \""+c+"/"+x+".source()\");";
            if(key=="units")
                return string("{\"source\":\"")+(keep?"archive":"live")+"\",\"channel\":\""+c+x+"\",\""+(active?"symbol":"unit")+"\":\""+(active?"msec":"ms")+"\",\"desc\":\""+y+" ms\"},";
            if(key=="scope"){
                const bool section=i>=rows*2/3;
                return string(i==rows*2/3?"// compatibility\n":"")+"entry_"+x+" = registry."+(after&&!section?"":"staging.")+"find(\""+c+y+"\");";
            }
            if(key=="export")
                return x+",\""+c+",queued,"+y+"\","+(keep?"paused":after?"pending":"queued");
            return string("proxy_pass http://")+(keep?"gray":after?"green":"blue")+"/"+c+"/"+x+"/"+y+(active?"/current":"")+";";
        };
        if(i){src+='\n';dst+='\n';}
        src+=line(false);dst+=line(true);
    }
    return {src,dst};
}
} // namespace independent_changes
