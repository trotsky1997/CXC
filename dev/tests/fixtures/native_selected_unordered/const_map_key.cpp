// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
#include <unordered_set>
int main(){std::unordered_map<int,int> m;m.emplace(1,2);m.begin()->first=3;return 0;}
