// SPDX-License-Identifier: Apache-2.0
#include <expected>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Tracked{
    inline static int live=0;
    int value;
    explicit Tracked(int n)noexcept:value(n){++live;}
    Tracked(const Tracked& n):value(n.value){++live;}
    Tracked(Tracked&& n)noexcept:value(n.value){n.value=-1;++live;}
    Tracked& operator=(const Tracked& n){value=n.value;return *this;}
    Tracked& operator=(Tracked&& n)noexcept{value=n.value;n.value=-1;return *this;}
    ~Tracked(){--live;}
};
struct Immovable{
    int value;explicit Immovable(int n):value(n){}
    Immovable(const Immovable&)=delete;Immovable(Immovable&&)=delete;
};
struct PotentialThrow{explicit PotentialThrow(int){}};
struct NothrowList{
    int total=0;
    explicit NothrowList(std::initializer_list<int> values,int extra=0)noexcept:total(extra){for(int n:values)total+=n;}
};
template<class X>concept EmplaceInt=requires(X& value){value.emplace(3);};
constexpr bool constexpr_expected(){
    std::expected<int,int> value(3),error(std::unexpect,7);
    value.swap(error);
    if(value || value.error()!=7 || *error!=3)return false;
    value.emplace(9);
    auto mapped=value.transform([](int n){return n*2;});
    auto failed=std::expected<void,int>(std::unexpect,4).transform_error([](int n){return n+1;});
    return mapped==18 && !failed && failed.error()==5;
}
static_assert(constexpr_expected());
static_assert(std::is_trivially_destructible_v<std::expected<int,int>>);
static_assert(std::is_trivially_copy_constructible_v<std::expected<int,int>>);
static_assert(!std::is_copy_constructible_v<std::expected<std::unique_ptr<int>,int>>);
static_assert(!EmplaceInt<std::expected<PotentialThrow,int>>);
int main(){
    std::expected<int,int> value;
    expect(value && *value==0 && !value.has_error());
    value=std::unexpected(5);
    expect(!value && value.error()==5 && value.value_or(9)==9);
    value=11;
    expect(value==11 && value.error_or(7)==7);
    {
        std::expected<Tracked,Tracked> first(std::in_place,5),second(std::unexpect,9);
        expect(Tracked::live==2);
        first=std::unexpected(Tracked(7));
        expect(!first && first.error().value==7 && Tracked::live==2);
        second.emplace(11);
        first.swap(second);
        expect(first && first->value==11 && !second && second.error().value==7 && Tracked::live==2);
        auto copied=first;
        copied=second;
        expect(!copied && copied.error().value==7 && Tracked::live==3);
    }
    expect(Tracked::live==0);
    std::expected<std::unique_ptr<int>,int> owner(std::in_place,new int(42));
    auto moved=std::move(owner);
    expect(owner && !*owner && moved && **moved==42);
    std::expected<int,int> zero=0;
    std::expected<bool,int> boolean(zero);
    expect(boolean && !*boolean);
    zero=std::unexpected(8);
    std::expected<bool,int> failed_boolean(zero);
    expect(!failed_boolean && failed_boolean.error()==8);
    std::expected<int,std::string> error(std::unexpect,"bad");
    int calls=0;
    auto skipped=error.and_then([&](int n){++calls;return std::expected<long,std::string>(n);});
    expect(!skipped && skipped.error()=="bad" && calls==0);
    auto recovered=error.or_else([](const std::string&){return std::expected<int,int>(4);});
    expect(recovered==4);
    auto changed=error.transform_error([](const std::string& s){return int(s.size());});
    expect(!changed && changed.error()==3);
    auto immovable=std::expected<int,int>(6).transform([](int n){return Immovable(n);});
    expect(immovable->value==6);
    auto immovable_error=std::expected<int,int>(std::unexpect,7).transform_error([](int n){return Immovable(n);});
    expect(!immovable_error && immovable_error.error().value==7);
    auto discarded=std::expected<int,int>(8).transform([&](int n){calls+=n;});
    expect(discarded && calls==8);
    std::expected<void,int> success;
    auto chained=success.and_then([]{return std::expected<int,int>(12);});
    expect(chained==12);
    auto produced=success.transform([]{return 13;});
    expect(produced==13);
    std::expected<void,int> void_error(std::unexpect,9);
    success.swap(void_error);
    expect(!success && success.error()==9 && void_error);
    success.emplace();
    expect(success && success==std::expected<void,int>{});
    std::expected<NothrowList,int> list(std::in_place,std::initializer_list<int>{1,2});
    list.emplace({3,4},10);
    expect(list->total==17);
    expect(std::expected<int,int>(std::unexpect,5)==std::unexpected(5));
    return finish();
}
