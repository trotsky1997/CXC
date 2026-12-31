// SPDX-License-Identifier: Apache-2.0
#include <optional>
struct TooLarge { unsigned char data[1025]; };
unsigned long long rejected_optional_extent() {
    return sizeof(std::optional<TooLarge>);
}
