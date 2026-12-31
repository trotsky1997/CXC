// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using outside_selected_arity=std::common_type<int,int,int>::type;
int main(){return 42;}
