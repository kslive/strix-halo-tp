// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"
namespace st::paired_settings {
drafts::Study verify(const Json& data);
Text summary(const drafts::List& records,bool ru);
} // namespace st::paired_settings
