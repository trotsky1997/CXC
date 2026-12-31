// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <vector>
int main(){ std::span<int> view=std::vector<int>{1,2}; return view[0]; }
