#pragma once
#include "weights.hpp"
#include <bit>
namespace st {
static_assert(std::endian::native==std::endian::little);
template<class T> void append(Text& buf,T v){
    static_assert(std::is_arithmetic_v<T>);buf.append(reinterpret_cast<const char*>(&v),sizeof(T));
}
template<class T> void put(Text& buf,size_t i,T v){
    static_assert(std::is_arithmetic_v<T>);
    require(i<=buf.size()&&sizeof(T)<=buf.size()-i,"header overflow");std::memcpy(buf.data()+i,&v,sizeof v);
}
template<class T> T get(View buf,size_t i){
    static_assert(std::is_arithmetic_v<T>);
    require(i<=buf.size()&&sizeof(T)<=buf.size()-i,"truncated header");T v;std::memcpy(&v,buf.data()+i,sizeof v);return v;
}
inline void put_text(Text& buf,View s){append<u64>(buf,s.size());buf+=s;}
inline u64 aligned(u64 size){return add(size,31)&~u64{31};}
struct Tensor{Text name;std::vector<u64> dims;u32 type;u64 offset;size_t position;};
struct Header{
    Json fields=Json::object();
    std::vector<Tensor> tensors;
    size_t end=0;
    Text bytes;
    explicit Header(const Fd& file);
};
u32 q2_target(View key,u32 t);
Text indexers(Text data);
fs::path stage_mini(const fs::path& data,const std::vector<fs::path>& files,View bytes);
Text extend_draft(Text header,u64 size);
Text add_feature(const Header& h);
}
