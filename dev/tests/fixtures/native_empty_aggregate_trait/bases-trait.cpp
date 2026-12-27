// SPDX-License-Identifier: Apache-2.0
struct Base { int value; };
struct Derived : Base {};
static_assert(__is_constructible(Derived,int));
