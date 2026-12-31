// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
static_assert(std::is_same<std::add_lvalue_reference<int&&>::type,int&&>::value);
int main(){return 42;}
