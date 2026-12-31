// SPDX-License-Identifier: Apache-2.0
#include <vector>
struct Owner { explicit Owner(unsigned); };
void refuse(unsigned* first, unsigned* last) { std::vector<Owner> values(first, last); }
