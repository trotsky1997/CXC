// SPDX-License-Identifier: Apache-2.0
#include <string_view>
// Actual header-only selection must not synthesize a throwing runtime.
int main(int argc,char**) {
    const char bytes[3]={'a','b','c'};
    const std::string_view v(bytes,3);
    return static_cast<int>(v.substr(static_cast<std::size_t>(argc)).size());
}
