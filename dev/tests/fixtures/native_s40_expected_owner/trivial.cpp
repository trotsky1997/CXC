// SPDX-License-Identifier: Apache-2.0
#include <expected>
#include <utility>
#include <type_traits>

using Value=std::expected<int,int>;
using Done=std::expected<void,int>;
static_assert(__is_trivially_copyable(Value) && __is_trivially_copyable(Done));
static_assert(std::is_same_v<decltype(std::declval<Value&>().value()),int&>);
static_assert(std::is_same_v<decltype(std::declval<const Value&>().value()),const int&>);
static_assert(std::is_same_v<decltype(std::declval<Value&&>().value()),int&&>);
static_assert(std::is_same_v<decltype(std::declval<const Value&&>().value()),const int&&>);
int main() {
    Value good(7);
    const auto& frozen=good;
    if(&good.value()!=&*good || &frozen.value()!=&*frozen)return 1;
    good.value()=33;
    if(std::move(frozen).value()!=33 || std::move(good).value()!=33)return 2;
    Value bad(std::unexpected<int>(19));
    const Value& fixed=bad;
    try{bad.value();return 3;}catch(std::bad_expected_access<int>& x){
        if(x.error()!=19)return 4;
        x.error()=8;
    }
    if(bad.error()!=19)return 5;
    try{fixed.value();return 6;}catch(const std::bad_expected_access<void>& x){if(!x.what())return 7;}
    try{std::move(bad).value();return 8;}catch(const std::bad_expected_access<int>& x){if(x.error()!=19)return 9;}
    try{std::move(fixed).value();return 10;}catch(const std::bad_expected_access<int>& x){if(x.error()!=19)return 11;}
    const Done success;
    success.value();
    Done{}.value();
    Done failure(std::unexpected<int>(23));
    try{failure.value();return 12;}catch(const std::bad_expected_access<int>& x){if(x.error()!=23)return 13;}
    try{std::move(failure).value();return 14;}catch(const std::bad_expected_access<int>& x){if(x.error()!=23)return 15;}
    return 42;
}
