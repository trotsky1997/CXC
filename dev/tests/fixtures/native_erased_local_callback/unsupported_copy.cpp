// SPDX-License-Identifier: Apache-2.0
#include <cx/erased_local_callback.hpp>
struct Record {};
int main() {
    cx::rt::erased_local_callback<Record> first;
    cx::rt::erased_local_callback<Record> second(first);
    return second.occupied() ? 42 : 1;
}
