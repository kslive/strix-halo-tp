// SPDX-License-Identifier: MIT
#pragma once
#include <string>
#include <utility>
#include <array>
namespace heldout {
using std::string;
// This generator is only linked into the benchmark client.
inline std::pair<string,string> sample(string key,unsigned seed,unsigned rows){
    auto d=[](auto n){return std::to_string(n);};
    string q,r;
    if(key=="rust")q="Write Rust unit test assertions from the following input and output pairs. Use this exact spelling on each line: assert_eq!(parse_port(\"SOURCE\"), Some(TARGET));\nKeep the pairs in order and return the assertions only. No code fences.\n";
    else if(key=="cmake")q="I need a list of CMake commands, one per line. Each input record is a file number then a module number separated by a slash. Print target_sources(modMODULE PRIVATE src/fFILE.cc) with the actual numbers. Preserve the order, no Markdown or explanation.\n";
    else if(key=="ordered")q="На входе таблица из трёх столбцов, разделитель — точка с запятой. Верни только JSON-массив, без пояснений. Для каждой строки создай объект с полями bin (третий столбец, число), tag (первый столбец, строка), mass (второй столбец, число). Сохрани порядок строк.\n";
    else if(key=="config")q="For each pair below write one TOML entry in the exact form zone_ID = \"VALUE\" on its own line. Keep the order and return only the TOML, without fences or comments.\n";
    else if(key=="selected")q="Выбери строки с отметкой add. Верни только номера из этих строк в исходном порядке в виде JSON-массива чисел. Строки с отметкой skip не включай. Не добавляй других полей и текста.\n";
    else if(key=="schema")q="Output a TypeScript field declaration for each row below. Each input row has the field number followed by a colon and the type code. For code S use string, for N use number and for B use boolean. Use the exact form readonly pNUMBER: TYPE; on its own line. Return only these lines, in order, without fences.\n";
    else return {};
    if(key=="ordered"||key=="selected")r="[";
    for(unsigned i=0;i<rows;++i){
        auto x=d(10000u+((seed%9001u)*2791u+i*4421u)%51001u);
        auto y=d(123u+((seed%4091u)*271u+i*397u)%857u);
        auto z=d(2302u+((seed%4007u)*1123u+i*317u)%7253u);
        if(key=="rust"){
            q+=x+" "+x+"\n";r+="assert_eq!(parse_port(\""+x+"\"), Some("+x+"));\n";
        }else if(key=="cmake"){
            q+=x+"/"+y+"\n";r+="target_sources(mod"+y+" PRIVATE src/f"+x+".cc)\n";
        }else if(key=="ordered"){
            q+="tg"+x+";"+y+";"+z+"\n";if(i)r+=",";
            r+="{\"bin\":"+z+",\"tag\":\"tg"+x+"\",\"mass\":"+y+"}";
        }else if(key=="config"){
            string label=string("сектор-")+z;
            q+=y+" "+label+"\n";r+="zone_"+y+" = \""+label+"\"\n";
        }else if(key=="selected"){
            const bool add=((seed+i*89u+i*i*41u)%17u<12u);
            q+=x+(add?" add\n":" skip\n");
            if(add){if(r.size()>1)r+=",";r+=x;}
        }else{
            constexpr std::array<const char*,3> types{"number","string","boolean"};
            auto k=(seed+i*193u+i*i*691u)%13u%3u;
            q+=z+":"+"NSB"[k]+"\n";
            r+="readonly p"+z+": "+types[k]+";\n";
        }
    }
    if(key=="ordered"||key=="selected")r+="]";
    else r.pop_back();
    return {q,r};
}
} // namespace heldout
