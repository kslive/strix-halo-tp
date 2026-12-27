#pragma once
#include "common.hpp"
namespace st::lab {
struct Csv {
    std::istringstream input;
    size_t width;
    Csv(View file, View header) : input{Text(file)}, width(1+std::count(header.begin(),header.end(),',')) {
        Text line;
        require(std::getline(input,line)&&trim(line,"\r")==header,"unexpected timings header");
    }
    bool next(Words& row){
        Text line;
        if(!std::getline(input,line))return false;
        row.clear();
        View s=trim(line,"\r");
        for(;;){
            size_t end=s.find(',');
            require(end!=0&&!s.empty()&&row.size()<width,"invalid CSV field");
            row.emplace_back(s.substr(0,end));
            if(end==s.npos)break;
            s.remove_prefix(end+1);
        }
        require(row.size()==width,"incomplete timings row");
        return true;
    }
};
}
