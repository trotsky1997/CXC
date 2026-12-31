// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <vector>
int main(){ const std::vector<int> values{1,2}; std::span<int> view(values); return view[0]; }
