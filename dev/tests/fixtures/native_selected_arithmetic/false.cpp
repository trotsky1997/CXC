// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
enum class E:int { value };
static_assert(std::is_arithmetic<E>::value,"enumeration is not arithmetic");
int main(){return 42;}
