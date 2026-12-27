// SPDX-License-Identifier: Apache-2.0
struct DeletedArg { DeletedArg(int)=delete; };
static_assert(!__is_constructible(DeletedArg,int));
struct Defaulted { Defaulted()=default; int x; };
// C++20 user-declared =default also excludes aggregate fallback. In
// C++17 parenthesized aggregate initialization was not available.
static_assert(!__is_constructible(Defaulted,int));
static_assert(__is_constructible(Defaulted));
struct LiveArg { int value; LiveArg(int x):value(x){} };
static_assert(__is_constructible(LiveArg,int));
int main(){ LiveArg live(42);return live.value; }
