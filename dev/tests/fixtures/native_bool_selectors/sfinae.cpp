// SPDX-License-Identifier: Apache-2.0
#include <cx/bool_selector_patterns.hpp>
template<bool B> cx::rt::enable_if_t<B,int> pick(int value){return value;}
template<bool B> int pick(...){return 7;}
static_assert(__is_same(cx::rt::enable_if_t<true>,void));
static_assert(__is_same(cx::rt::conditional_t<true,int&,unsigned>,int&));
static_assert(__is_same(cx::rt::conditional_t<false,int,unsigned&>,unsigned&));
int main(){
    if(pick<true>(42)!=42||pick<false>(42)!=7)return 1;
    return 42;
}
