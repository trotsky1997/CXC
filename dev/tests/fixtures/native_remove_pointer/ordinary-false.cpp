// SPDX-License-Identifier: Apache-2.0
#include <cx/remove_pointer_patterns.hpp>
static_assert(__is_same(cx::rt::remove_pointer_t<const int>,int));
int main(){return 42;}
