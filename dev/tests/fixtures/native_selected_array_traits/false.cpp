// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
static_assert(std::is_array<char*>::value,"pointer is not an array");
int main(){return 42;}
