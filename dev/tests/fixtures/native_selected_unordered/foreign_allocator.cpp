// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
#include <unordered_set>
struct A{};int main(){std::unordered_map<int,int,std::hash<int>,std::equal_to<int>,A> bad;return 0;}
