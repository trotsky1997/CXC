// SPDX-License-Identifier: Apache-2.0
#include <vector>
struct alignas(32) Over {int data;};
int main(){std::vector<Over> rejected;return 1;}
