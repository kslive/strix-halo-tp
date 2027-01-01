// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"
namespace st::paired_settings {
// Sampling profiles with a prompt cache keep their actual hit counts.
// Other profiles and the ordinary inference comparison still require zero.
void check_response(const Json& a,const Json& b,View alias,u64 prompt,u64 limit,
                    View name,bool require_identical);
drafts::Study verify(const Json& data);
Text summary(const drafts::List& records,bool ru);
} // namespace st::paired_settings
