// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
std::array<int,4> value_array(std::array<int,4> a) {
    a[1]=39;
    return a;
}
int modify_array(std::array<int,4>& a,const std::array<int,4>& source) {
    a[0]=source[1]+3;
    return *a.begin();
}
