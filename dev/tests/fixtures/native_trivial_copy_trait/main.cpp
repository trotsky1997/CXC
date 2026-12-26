// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <cstdint>
#include <string>
#include <vector>
#include <memory>
// Same value categories as real FlatMap / SmallList / Arena bitwise
// storage admission; no assumption that an owning class is copyable.
enum class Choice : unsigned int { one=1 };
struct Identity { const void* address; unsigned int count; };
struct Nested { Identity key; unsigned long values[3]; };
union ScalarUnion { unsigned long count; double real; };
struct DefaultOnly { int n; DefaultOnly():n(0){} };
struct MoveOnly {
    int n;
    MoveOnly()=default;
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&&)=default;
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly& operator=(MoveOnly&&)=default;
};
struct Copies { int n; Copies(const Copies& c):n(c.n){} };
struct Dtor { int n; ~Dtor() {} };
struct Virtual { virtual void f(){} };
struct NoEligible {
    NoEligible()=default;
    NoEligible(const NoEligible&)=delete;
    NoEligible(NoEligible&&)=delete;
    NoEligible& operator=(const NoEligible&)=delete;
    NoEligible& operator=(NoEligible&&)=delete;
};
struct OwnsText { std::string text; };
static_assert(std::is_trivially_copyable<int>::value);
static_assert(std::is_trivially_copyable_v<const volatile unsigned int>);
static_assert(std::is_trivially_copyable_v<double>);
static_assert(std::is_trivially_copyable_v<Choice>);
static_assert(std::is_trivially_copyable_v<const void*>);
static_assert(std::is_trivially_copyable_v<int*>);
static_assert(std::is_trivially_copyable_v<int[3]>);
static_assert(std::is_trivially_copyable_v<int[]>);
static_assert(std::is_trivially_copyable_v<Identity>);
static_assert(std::is_trivially_copyable_v<Nested>);
static_assert(std::is_trivially_copyable_v<ScalarUnion>);
static_assert(std::is_trivially_copyable_v<DefaultOnly>);
static_assert(std::is_trivially_copyable_v<MoveOnly>);
static_assert(!std::is_trivially_copyable_v<void>);
static_assert(!std::is_trivially_copyable_v<int&>);
static_assert(!std::is_trivially_copyable_v<int&&>);
static_assert(!std::is_trivially_copyable_v<Copies>);
static_assert(!std::is_trivially_copyable_v<Dtor>);
static_assert(!std::is_trivially_copyable_v<Virtual>);
static_assert(!std::is_trivially_copyable_v<NoEligible>);
static_assert(!std::is_trivially_copyable_v<Dtor[2]>);
static_assert(!std::is_trivially_copyable_v<std::string>);
static_assert(!std::is_trivially_copyable_v<std::vector<uint64_t>>);
static_assert(!std::is_trivially_copyable_v<std::unique_ptr<int>>);
static_assert(!std::is_trivially_copyable_v<OwnsText>);
static_assert(std::is_same<typename std::is_trivially_copyable<Identity>::type,
                           std::true_type>::value);
int main(){return 42;}
