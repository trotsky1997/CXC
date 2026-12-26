// SPDX-License-Identifier: Apache-2.0
#include <map>
int main(){std::map<int,int> m;m.emplace(1,2);m.begin()->first=3;return 0;}
