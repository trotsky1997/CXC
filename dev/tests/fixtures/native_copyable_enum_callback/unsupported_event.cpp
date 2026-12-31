// SPDX-License-Identifier: Apache-2.0
#include <cx/copyable_enum_callback.hpp>
struct Record {};
int main() {
    cx::rt::copyable_enum_callback<int,Record> wrong;
    return wrong ? 42 : 1;
}
