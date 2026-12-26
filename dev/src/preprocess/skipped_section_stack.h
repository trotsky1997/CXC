// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <vector>

// Actual skipped conditional nesting keeps one Boolean else-seen state per
// level. No proxy/reference representation is required by its callers.
using SkippedSectionStack = std::vector<uint8_t>;
