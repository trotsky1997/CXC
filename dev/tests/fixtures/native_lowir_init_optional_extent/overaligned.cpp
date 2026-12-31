// SPDX-License-Identifier: Apache-2.0
#include <optional>
struct alignas(32) Overaligned { unsigned char data[32]; };
unsigned long long rejected_optional_alignment() {
    return sizeof(std::optional<Overaligned>);
}
