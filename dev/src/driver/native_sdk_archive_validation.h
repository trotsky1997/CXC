// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace driver {
// Verify the actual closed native-minimal runtime archive material, not a
// manifest assertion, without reading paths or executing any member.
// On failure count is zero and error names the failed structural contract.
bool validate_native_sdk_archive(const std::vector<uint8_t>& bytes,
                                 uint64_t& member_count,std::string& error,bool system=false,bool network=false,bool freestanding_errno=false);
}
