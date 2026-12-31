// SPDX-License-Identifier: Apache-2.0
struct Bits { unsigned value:3; };
static_assert(sizeof(Bits)==4);
static_assert(__is_constructible(Bits,unsigned));
