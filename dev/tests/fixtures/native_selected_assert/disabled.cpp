// SPDX-License-Identifier: Apache-2.0
#define NDEBUG
#include <cassert>
constexpr bool disabled_constant(){
    assert(undeclared_constexpr_symbol);
    return true;
}
static_assert(disabled_constant());
int main(){
    int count=0;
    assert(++count!=0);
    assert(undeclared_disabled_symbol,another_undeclared_disabled_symbol);
    if(count!=0)return 1;
    return 42;
}
