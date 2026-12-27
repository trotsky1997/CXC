// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
static_assert(std::is_enum<int>::value,"int is not an enumeration");
int main(){return 42;}
