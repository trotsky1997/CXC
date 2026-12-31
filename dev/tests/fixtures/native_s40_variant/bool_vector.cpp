// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <vector>
void test(std::vector<bool>& values){ std::span<const bool> view(values); }
