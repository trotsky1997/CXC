// SPDX-License-Identifier: Apache-2.0
struct Inner { int x; };
struct Flat { Inner a; int b; };
static_assert(__is_constructible(Flat,Inner,int));
static_assert(__is_trivially_constructible(Flat,Inner,int));
static_assert(!__is_constructible(Flat,int,int));
int main() {
    Flat value(Inner{40},2);
    return value.a.x + value.b;
}
