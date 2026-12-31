// SPDX-License-Identifier: Apache-2.0
#include <string>
struct CustomAllocator : std::allocator<wchar_t> {};
int main() {
    std::basic_string<wchar_t, std::char_traits<wchar_t>, CustomAllocator> unavailable;
    return unavailable.size() != 0;
}
