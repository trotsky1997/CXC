// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
constexpr int values[]={1,2,1};
static_assert(std::count(values,values+3,1)==3,"count only matches equal elements");
int main(){return 42;}
