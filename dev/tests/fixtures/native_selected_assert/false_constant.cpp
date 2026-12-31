// SPDX-License-Identifier: Apache-2.0
#include <cassert>
constexpr bool rejected(){assert(false);return true;}
static_assert(rejected());
int main(){return 0;}
