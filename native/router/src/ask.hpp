#pragma once
#include "net.hpp"
namespace station {
struct Ask{
    Text raw,id;
    size_t start=0,end=0;
    bool stream=false;
    explicit Ask(Text body);
    void replace_id(View name);
};
}
