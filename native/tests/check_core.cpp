#include "common.hpp"
using namespace st;
int main(){return command([]{
    require(sha256("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA-256 test vector");
    require(quote("a b'")=="'a b'\"'\"''","shell quoting");
    require(median({8,9,10,1})==8.5&&harmonic({20,20})==20,"statistics");
    rejects([]{parse_json(R"({"ok":1,"a":{"x":0,"x":1}})");});
    rejects([]{integer("-1");});rejects([]{mul(UINT64_MAX,2);});
    rejects([]{count(Json(true));});
    TempDir d(fs::temp_directory_path());
    write_new(d.path/"a","test\n");write_new(d.path/"b","original");
    rejects([&]{move_new(d.path/"a",d.path/"b");});
    require(read_file(d.path/"b")=="original","clobbered output");
    Fd f(::open((d.path/"a").c_str(),O_RDONLY));
    require(file_hash(f.get(),0,5)=="9daeafb9864cf43055ae93beb0afd6c7d144bfa4","Git blob digest");
});}
