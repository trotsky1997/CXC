// SPDX-License-Identifier: Apache-2.0
#include <utility>
static_assert(__is_same(decltype(std::declval<int>()),int&&));
static_assert(__is_same(decltype(std::declval<int&>()),int&));
static_assert(__is_same(decltype(std::declval<const int&>()),const int&));
static_assert(__is_same(decltype(std::declval<int&&>()),int&&));
static_assert(noexcept(std::declval<int&>()));
struct NoCopy{int value;NoCopy() noexcept:value(42){} NoCopy(const NoCopy&)=delete;NoCopy(NoCopy&&)=delete;};
int category(int&) noexcept{return 1;} int category(int&&) noexcept{return 2;}
int main(){
    int n=42;NoCopy owner;
    NoCopy&& ref=std::move(owner);
    if(&ref!=&owner||ref.value!=42)return 1;
    int&& m=std::move(n);if(&m!=&n||category(std::move(n))!=2||category(std::forward<int&>(n))!=1||category(std::forward<int>(n))!=2)return 2;
    std::pair<int,unsigned> pair{42,7u};if(pair.first!=42||pair.second!=7u)return 3;
    return 42;
}
