// SPDX-License-Identifier: Apache-2.0
#include <cx/native_allocator.hpp>
struct alignas(32) Over { int value; };
int main(){std::allocator<Over> a; (void)a.allocate(1); return 1;}
