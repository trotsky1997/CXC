// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <string_view>
int main() {
    std::span<char> invalid(std::string_view("borrowed"));
    return invalid.size();
}
