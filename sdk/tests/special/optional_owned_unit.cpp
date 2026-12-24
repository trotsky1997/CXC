// SPDX-License-Identifier: Apache-2.0
#include <optional>
#include <memory>
#include <type_traits>
#include <utility>
#include <cstdint>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Tracked {
    inline static int live=0,destroyed=0,assigned=0;
    int value;
    explicit Tracked(int n):value(n){++live;}
    Tracked(const Tracked& x):value(x.value){++live;}
    Tracked(Tracked&& x)noexcept:value(x.value){x.value=-1;++live;}
    Tracked& operator=(const Tracked& x){value=x.value;++assigned;return *this;}
    Tracked& operator=(Tracked&& x)noexcept{value=x.value;x.value=-1;++assigned;return *this;}
    ~Tracked(){--live;++destroyed;}
};
struct MoveOnly {
    int value;
    explicit MoveOnly(int n):value(n){}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&& other)noexcept:value(other.value){other.value=-1;}
    MoveOnly& operator=(MoveOnly&& other)noexcept{value=other.value;other.value=-1;return *this;}
};
struct Immovable {
    int value;
    explicit Immovable(int n):value(n){}
    Immovable(const Immovable&)=delete;
    Immovable(Immovable&&)=delete;
};
struct Item {
    int value;
    int doubled()const{return value*2;}
    std::optional<int> next()const{return value+1;}
};
struct alignas(64) Aligned { int value; explicit Aligned(int n):value(n){} };
constexpr bool constexpr_optional() {
    std::optional<int> empty;
    if(empty || empty.value_or(7)!=7) return false;
    empty.emplace(3);
    auto mapped=empty.transform([](int x){return x*4;});
    empty.reset();
    return !empty && mapped==12 && mapped.and_then([](int x){return std::optional<int>(x+1);})==13;
}
static_assert(constexpr_optional());
static_assert(std::is_trivially_destructible_v<std::optional<int>>);
static_assert(std::is_trivially_copy_constructible_v<std::optional<int>>);
static_assert(!std::is_copy_constructible_v<std::optional<MoveOnly>>);
static_assert(std::is_move_constructible_v<std::optional<MoveOnly>>);
int main() {
    {
        std::optional<Tracked> a;
        expect(!a && Tracked::live==0);
        a.emplace(10);
        expect(a->value==10 && Tracked::live==1);
        std::optional<Tracked> b(a),c;
        expect(Tracked::live==2);
        c=b;
        expect(Tracked::live==3 && c->value==10);
        c=b;
        expect(Tracked::live==3 && Tracked::assigned==1);
        b.reset();
        b.reset();
        expect(Tracked::live==2 && Tracked::destroyed==1);
        a.emplace(11);
        expect(a->value==11 && Tracked::live==2 && Tracked::destroyed==2);
        c.swap(b);
        expect(!c && b->value==10 && Tracked::live==2);
        a=std::nullopt;
        expect(!a && Tracked::live==1);
    }
    expect(Tracked::live==0);
    std::optional<MoveOnly> original(std::in_place,7);
    std::optional<MoveOnly> moved(std::move(original));
    expect(original && original->value==-1 && moved->value==7);
    moved.swap(original);
    expect(original->value==7 && moved->value==-1);
    auto owner=std::make_optional<std::unique_ptr<int>>(new int(42));
    auto owner_moved=std::move(owner);
    expect(owner && !*owner && owner_moved && **owner_moved==42);
    std::optional<int> integer=0;
    std::optional<bool> converted(integer);
    expect(converted && !*converted);
    integer=std::nullopt;
    converted=integer;
    expect(!converted);
    std::optional<std::optional<int>> nested(integer);
    expect(nested && !*nested);
    std::optional<int> short_value=23;
    std::optional<long> long_value(short_value);
    expect(long_value && *long_value==23);
    int calls=0;
    auto skipped=integer.and_then([&](int){++calls;return std::optional<int>(1);});
    expect(!skipped && calls==0);
    auto recovered=integer.or_else([&]{++calls;return std::optional<int>(9);});
    expect(recovered==9 && calls==1);
    auto retained=recovered.or_else([&]{++calls;return std::optional<int>(10);});
    expect(retained==9 && calls==1);
    std::optional<Item> item(std::in_place,Item{5});
    expect(item.transform(&Item::doubled)==10 && item.and_then(&Item::next)==6);
    auto immovable=std::optional<int>(8).transform([](int n){return Immovable(n);});
    expect(immovable->value==8);
    const std::optional<int> constant=4;
    expect(constant.transform([](const int& n){return n+1;})==5);
    expect(std::optional<int>(3)<std::optional<int>(4));
    expect(std::optional<int>{}<std::optional<int>(0));
    expect(std::optional<int>{}==std::nullopt && std::nullopt==std::optional<int>{});
    expect(4==constant && (constant<=>4)==0);
    expect(std::hash<std::optional<int>>{}(constant)==std::hash<int>{}(4));
    std::optional<Aligned> aligned(std::in_place,1);
    expect(reinterpret_cast<std::uintptr_t>(std::addressof(*aligned))%64==0);
    return finish();
}
