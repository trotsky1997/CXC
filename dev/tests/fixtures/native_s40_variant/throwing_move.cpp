// SPDX-License-Identifier: Apache-2.0
#include <variant>
struct Risk {
    Risk(Risk&&) noexcept(false) {}
};
int main(){ std::variant<int,Risk> value; return 0; }
