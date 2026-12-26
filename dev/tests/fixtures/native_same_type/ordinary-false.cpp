// SPDX-License-Identifier: Apache-2.0
#include <cx/same_type_patterns.hpp>
static_assert(cx::rt::is_same<int,const int>::value);
int main(){return 42;}
