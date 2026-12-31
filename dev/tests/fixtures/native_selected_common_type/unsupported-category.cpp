// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
using outside_selected_scope=std::common_type<int,double>::type;
int main(){return 42;}
