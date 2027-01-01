// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

// A transfer schedule can change the number of reads without changing the model.
// Count whole packets directly from the GGUF metadata, independently of the
// pipeline's rounding carry. Invalid or incomplete inventories have zero totals.
namespace strix_mixed_reads {
using u64=std::uint64_t;
struct Matrix {
    enum class Kind : unsigned { down, gate, up };
    Kind kind;
    u64 rows, width, type, copies;
    constexpr bool operator==(const Matrix&)const=default;
};
struct Volume {
    u64 tensors=0,messages=0,payload=0,per_rank=0,independent=0;
    constexpr bool operator==(const Volume&)const=default;
};
constexpr Volume counts(std::span<const Matrix> layout,unsigned layers,
                        unsigned eighths,bool narrow_only) {
    constexpr u64 limit=u64{32}<<20;
    if((layers!=40 && layers!=48) || (eighths!=3 && eighths!=5 && eighths!=7 &&
        !(eighths==4 && layers==40 && narrow_only))
        || layout.empty() || layout.size()>3*layers) return {};
    Volume out;
    std::array<u64,3> seen{};
    for(std::size_t i=0;i<layout.size();++i) {
        const auto m=layout[i];
        const auto k=static_cast<unsigned>(m.kind);
        if(k>=3 || !m.copies || m.copies>layers-seen[k] || m.type>42 ||
           !m.rows || m.rows%8 || m.rows>(u64{1}<<24) || !m.width || m.width>limit ||
           (k==0 && m.width>2048) || (k!=0 && m.rows>8192))return {};
        for(std::size_t j=0;j<i;++j){
            const auto v=layout[j];
            if(v.kind==m.kind && v.type==m.type && v.rows==m.rows && v.width==m.width)
                return {};
        }
        seen[k]+=m.copies;
        const u64 amount=m.copies*m.rows*m.width;
        if(narrow_only && k!=0){
            out.independent+=amount;
            continue;
        }
        out.tensors+=m.copies;
        out.per_rank+=amount;
        const u64 step=limit/m.width*8/eighths;
        for(u64 before=0;before<m.rows;before+=step) {
            const u64 after=step<m.rows-before?before+step:m.rows;
            const u64 bytes=(after*eighths/8-before*eighths/8)*m.width;
            if(bytes>limit)return {};
            if(bytes){
                out.messages+=m.copies;
                out.payload+=bytes*m.copies;
            }
        }
    }
    for(auto number:seen)if(number!=layers)return {};
    if(out.tensors!=layers*(narrow_only?1U:3U) || out.messages<out.tensors ||
       out.payload*8!=out.per_rank*eighths)return {};
    return out;
}
} // namespace strix_mixed_reads
