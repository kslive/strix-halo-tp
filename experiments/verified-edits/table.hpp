// SPDX-License-Identifier: MIT
#pragma once
#include "study.hpp"

namespace st::edits {
inline Text decimal(double x,int places,bool ru){
    auto s=fixed(x,places);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
inline Text duration(u64 us,bool ru){
    return decimal(static_cast<double>(us)/1e6,2,ru);
}
inline Text summary(const std::vector<Run>& runs,bool ru){
    require(!runs.empty()&&runs[0].total>0,"empty edit table");
    std::ostringstream s;
    s<<(ru?"| Вариант | Все задачи, с | Изменение | Верно | Совпало полностью | Потери / прибавка | Повторы | Ошибки |\n":
            "| Variant | All tasks, s | Change | Passed | Identical | Lost / gained | Repeats | Errors |\n")
        <<"|:--|--:|--:|--:|--:|--:|--:|--:|\n";
    for(size_t i=0;i<runs.size();++i){
        const auto& r=runs[i];
        const double change=100.0*(static_cast<double>(r.total)/static_cast<double>(runs[0].total)-1);
        s<<"| "<<r.mode<<" | "<<duration(r.total,ru)<<" | "<<(i?decimal(change,2,ru)+"%":"—")
         <<" | "<<r.passed<<"/6 | "<<r.exact<<"/6 | "<<r.lost<<" / "<<r.recovered
         <<" | "<<r.loops<<" | "<<r.invalid<<" |\n";
    }
    return s.str();
}
inline Text details(const std::vector<Run>& runs,bool ru){
    std::ostringstream s;
    s<<(ru?"| Вариант | Задача | Токенов | До первого, с | Выдача, ток/с | Всего, с | Участков | Принято из текста | Совпало |\n":
            "| Variant | Task | Tokens | First token, s | Decode, tok/s | Total, s | Spans | Matched draft tokens | Identical |\n")
      <<"|:--|:--|--:|--:|--:|--:|--:|--:|:--|\n";
    for(size_t i:{0U,1U,3U,5U}){
        for(const auto& r:runs){
            const auto& row=r.rows.at(i);
            s<<"| "<<r.mode<<" | "<<row.task<<" | "<<row.n
             <<" | "<<duration(row.first,ru)<<" | "<<(row.rate()?decimal(row.rate(),2,ru):"—")
             <<" | "<<duration(row.wall,ru)<<" | "<<row.regions<<" | ";
            if(row.offered)s<<row.hit<<" / "<<row.offered;else s<<"—";
            s<<" | "<<(row.exact?(ru?"да":"yes"):(ru?"нет":"no"))<<" |\n";
        }
    }
    return s.str();
}
inline Text spans(const std::vector<Run>& runs,bool ru){
    std::ostringstream s;
    s<<(ru?"| Вариант | Задача | Принято / предложено в каждом блоке | Всего |\n":
           "| Variant | Task | Accepted / proposed in each span | Total |\n")
      <<"|:--|:--|:--|--:|\n";
    for(const auto& r:runs){
        for(const auto& row:r.rows){
            if(row.spans.empty())continue;
            s<<"| "<<r.mode<<" | "<<row.task<<" | ";
            size_t pos=0;
            for(const auto& [n,a]:row.spans){
                if(pos++)s<<(pos%5==1?"<br>":" · ");
                s<<a<<"/"<<n;
            }
            s<<" | "<<row.hit<<"/"<<row.offered<<" |\n";
        }
    }
    return s.str();
}
inline Text tools(const std::vector<Run>& runs,bool ru){
    std::ostringstream s;
    s<<(ru?"| Вариант | Задача | Время целиком, с | Правильно | Совпало |\n":
            "| Variant | Task | All turns, s | Passed | Identical |\n")
     <<"|:--|:--|--:|:--|:--|\n";
    for(size_t i:{2U,4U}){
        for(const auto& r:runs){
            const auto& row=r.rows.at(i);
            auto yn=[&](bool v){return v?(ru?"да":"yes"):(ru?"нет":"no");};
            s<<"| "<<r.mode<<" | "<<row.task<<" | "<<duration(row.wall,ru)<<" | "<<yn(row.passed)
             <<" | "<<yn(row.exact)<<" |\n";
        }
    }
    return s.str();
}
}
