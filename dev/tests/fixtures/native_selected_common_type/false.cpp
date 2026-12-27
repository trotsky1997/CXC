// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
static_assert(std::is_same<std::common_type<unsigned,int>::type,int>::value);
int main(){return 42;}
