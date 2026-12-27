// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using Invalid=std::underlying_type<int>::type;
int main(){return 42;}
