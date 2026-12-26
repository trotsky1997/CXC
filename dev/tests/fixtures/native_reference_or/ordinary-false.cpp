// SPDX-License-Identifier: Apache-2.0
#include <cx/reference_or_patterns.hpp>
static_assert(cx::rt::is_reference<const int*>::value);
int main(){return 42;}
