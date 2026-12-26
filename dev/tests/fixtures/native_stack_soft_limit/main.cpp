// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/stack_budget.h"
#include <cx/native_platform_linux.hpp>
#include <cx/native_output.hpp>
static_assert(stack_budget_from_soft_limit(0,false)==(4u<<20));
static_assert(stack_budget_from_soft_limit(0,true)==0);
static_assert(stack_budget_from_soft_limit(3,true)==1);
static_assert(stack_budget_from_soft_limit(8ull<<20,true)==(4u<<20));
static_assert(stack_budget_from_soft_limit(512ull<<20,true)==(256u<<20));
static_assert(stack_budget_from_soft_limit(1024ull<<20,true)==(256u<<20));
static_assert(stack_budget_from_soft_limit(static_cast<unsigned long long>(-1),true)==(256u<<20));
int main(){
    unsigned long long actual=123;
    if(cx::native::read_stack_soft_limit(actual)!=0)return 1;
    const auto derived=stack_budget_bytes(); // actual production query
    if(derived!=stack_budget_from_soft_limit(actual,true))return 2;
    auto& out=cx::native::standard_output();
    out.text("stack ").unsigned_decimal(actual).character(' ').unsigned_decimal(derived).character('\n').flush();
    return out.good()?42:3;
}
