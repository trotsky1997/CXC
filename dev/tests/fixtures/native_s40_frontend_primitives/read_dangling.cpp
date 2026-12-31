// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <vector>
int main(){return *std::ranges::find(std::vector<int>{1,2},1);}
