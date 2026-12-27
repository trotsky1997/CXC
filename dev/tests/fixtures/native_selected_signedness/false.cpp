// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
static_assert(std::is_unsigned<double>::value);
int main(){return 42;}
