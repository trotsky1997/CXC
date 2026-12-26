// SPDX-License-Identifier: Apache-2.0
#include <cx/pointer_predicate_patterns.hpp>
static_assert(cx::rt::is_pointer<int*&>::value);
int main(){return 42;}
