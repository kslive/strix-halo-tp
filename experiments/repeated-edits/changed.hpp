// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <string>
#include <utility>
namespace changes {
using std::string;
// This code runs in the test client only. One seed selects different
// identifiers, numeric fields, and the lines that must stay unchanged.
inline std::pair<string,string> sample(string key,unsigned seed,unsigned rows){
    if(!rows||rows>60)return {};
    string src,dst;
    if(key=="swift")src="Swift migration. In every switch case rename the .preview label to .inspect. Preserve the comments and the bodies.";
    else if(key=="python")src="Change only calls to disk.open to disk.read_text. Keep cache.open calls and string arguments unchanged.";
    else if(key=="routes")src="Migrate the TypeScript route declarations. Prepend the argument ctx, followed by one space, to each register call. For example, register(path, f) becomes register(ctx, path, f).";
    else if(key=="query")src="Remove the stage. qualifier from the table after FROM. Keep stage. inside quoted strings and comments. Copy each statement with its semicolon.";
    else if(key=="labels")src="В строках ресурса замени «Сумма» на «Итого» только справа от знака равенства. Остальной текст, все числа, пробелы, кавычки и точки с запятой сохрани.";
    else if(key=="events")src="Update each Kotlin invocation of the metrics client from submit to record and rename its named argument delay to delayMs. Do not edit the diagnostics client.";
    else return {};
    src+=key=="labels"?" Верни только исправленные строки в исходном порядке, без пояснений и без оформления Markdown.\n\n":
        " Return the updated lines only, in their original order, with exactly the same spacing elsewhere. No markdown or explanation.\n\n";
    constexpr std::array<const char*,7> colors{"birch","cedar","elm","cherry","larch","ash","maple"};
    constexpr std::array<const char*,5> verbs{"render","open","select","display","paint"};
    for(unsigned i=0;i<rows;++i){
        auto x=std::to_string(1000u+((seed%8969u)*1907u+i*403u)%8969u);
        auto y=std::to_string(11u+((seed%3779u)*79u+i*11u+i*i*31u)%861u);
        string c=colors[(seed+i*3+i*i*2)%colors.size()];
        string v=verbs[(seed+i*4+i/5)%verbs.size()];
        const bool same=((seed%97u+i*61u+i*i*73u)%113u<25u);
        auto line=[&](bool after)->string{
            if(key=="swift")
                return string("case .")+(after?"inspect":"preview")+"(."+c+x+"): "+v+"("+y+") // panel "+x;
            if(key=="python")
                return "note_"+x+" = "+(same?"cache.open":after?"disk.read_text":"disk.open")+"(\""+c+"/"+y+".txt\")";
            if(key=="routes")
                return string("register(")+(after?"ctx, ":"")+"\"/"+c+"/"+x+"\", "+v+"Page"+y+");";
            if(key=="query")
                return "SELECT 'stage."+c+x+"', value FROM "+(after?"":"stage.")+c+x+" WHERE id = "+y+";";
            if(key=="labels")
                return "\"Сумма."+x+"\" = \""+(after?"Итого":"Сумма")+" для секции "+y+"\";";
            return string(same?"diagnostics":"metrics")+"."+(after&&!same?"record":"submit")+
                "(\""+c+"."+x+"\", "+(after&&!same?"delayMs":"delay")+" = "+y+")";
        };
        if(i){src+='\n';dst+='\n';}
        src+=line(false);
        dst+=line(true);
    }
    return {src,dst};
}
} // namespace changes
