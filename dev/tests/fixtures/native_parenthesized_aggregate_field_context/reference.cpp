// SPDX-License-Identifier: Apache-2.0
struct Ref { int& value; };
static_assert(sizeof(Ref)==8);
static_assert(__is_constructible(Ref,int&));
