// SPDX-License-Identifier: Apache-2.0
#include <vector>
void bad(const int** begin, const int** end) { std::vector<int*> values(begin,end); }
