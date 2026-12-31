// SPDX-License-Identifier: Apache-2.0
#include <cx/unary_type_predicates.hpp>
static_assert(cx::rt::is_const<const int*>::value);
int main(){return 42;}
