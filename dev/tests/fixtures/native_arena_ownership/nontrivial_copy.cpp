// SPDX-License-Identifier: Apache-2.0
#include "support/memory/arena.h"
struct Copy {Copy(){} Copy(const Copy&) {}};
int main(){Arena arena;Copy source;(void)arena.copy_array(&source,1);return 42;}
