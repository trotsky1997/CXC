// SPDX-License-Identifier: Apache-2.0
#include "support/memory/arena.h"
struct Owned {~Owned() noexcept {}};
int main(){Arena arena;(void)arena.allocate_array<Owned>(1);return 42;}
