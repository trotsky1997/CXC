// SPDX-License-Identifier: Apache-2.0
#include <set>
struct Foreign{};
int main(){std::set<int,std::less<int>,Foreign> values;return values.empty()?42:1;}
