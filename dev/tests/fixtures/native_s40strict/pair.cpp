// SPDX-License-Identifier: Apache-2.0
// Actual production definitions. The two layouts share the same ABI classes
// but the bool field does not confer semantic value on its trailing padding.
#include "preprocess/expr/pp_arithmetic.h"
#include "sema/floating/binary128.h"

using Pair = sema::binary128::Bits;
static_assert(sizeof(PPValue) == 16 && alignof(PPValue) == 8);
static_assert(sizeof(Pair) == 16 && alignof(Pair) == 8);

PPValue preserve(PPValue x) { return x; }
Pair choose(Pair a, Pair b) { return b; }
PPValue replay(PPValue x) { return preserve(x); }
bool observe(Pair a, Pair b) { return choose(a, b).low == 42; }
bool high(Pair a, Pair b, Pair c) { return c.high == 42; }
bool forward_three(Pair a, Pair b, Pair c) { return high(a, b, c); }
