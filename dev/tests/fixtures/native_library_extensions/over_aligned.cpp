// SPDX-License-Identifier: Apache-2.0
#include <new>
struct alignas(64) Item { int value; };
Item* create() { return new (std::nothrow) Item[2]; }
