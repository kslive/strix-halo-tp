#pragma once
#include "common.hpp"
namespace st {
struct Transfers { Text table,chart; };
Transfers transfers(const Json& data,bool ru);
inline Text transfer_table(const Json& data,bool ru){return transfers(data,ru).table;}
}
