// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
static_assert(std::is_convertible<int*,int>::value);
int main(){return 0;}
