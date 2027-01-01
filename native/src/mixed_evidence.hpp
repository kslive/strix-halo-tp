// SPDX-License-Identifier: MIT
#pragma once
#include "transfer_load.hpp"

namespace st::mixed {
struct Result {
    Text model,alias,prior,method;
    relay::Report launches;
    drafts::Pair long_runs;
    size_t load_wins=0, read_wins=0;
};
Result verify(const Json& report,const Json& sizes,View expected_alias);
relay::Spread sensitivity(const relay::Report& runs);
} // namespace st::mixed
