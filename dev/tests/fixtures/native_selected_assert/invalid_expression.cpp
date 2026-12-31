// SPDX-License-Identifier: Apache-2.0
#include <cassert>
struct NoBoolean {};
int main(){assert(NoBoolean{});return 0;}
