// SPDX-License-Identifier: Apache-2.0
#include <span>
int main() {
    const int value[] = {12};
    auto bytes = std::as_writable_bytes(std::span<const int>(value));
    return bytes.size();
}
