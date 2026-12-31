// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <cstdint>
#include <string>
#include <vector>
#include <memory>
struct Plain { unsigned int count; const char* pointer; };
struct CopyNontrivial { int x; CopyNontrivial(const CopyNontrivial& other):x(other.x){} };
struct Noncopyable { Noncopyable()=default; Noncopyable(const Noncopyable&)=delete; };
struct PrivateDtor { private: ~PrivateDtor()=default; };
struct DeletedDtor { ~DeletedDtor()=delete; };
struct UserDtor { ~UserDtor(){} };
struct VirtualDtor { virtual ~VirtualDtor()=default; };
struct DefaultConstructor { DefaultConstructor(){} int x; };
struct Owns { std::string data; };
union ScalarUnion { unsigned long count; double floating; };
using Function=int();
static_assert(std::is_trivially_destructible<int>::value);
static_assert(std::is_trivially_destructible_v<const volatile unsigned int>);
static_assert(std::is_trivially_destructible_v<int*>);
static_assert(std::is_trivially_destructible_v<int&>);
static_assert(std::is_trivially_destructible_v<std::string&>);
static_assert(std::is_trivially_destructible_v<std::string&&>);
static_assert(std::is_trivially_destructible_v<Plain>);
static_assert(std::is_trivially_destructible_v<Plain[3]>);
static_assert(std::is_trivially_destructible_v<ScalarUnion>);
static_assert(std::is_trivially_destructible_v<DefaultConstructor>);
static_assert(std::is_trivially_destructible_v<CopyNontrivial>);
static_assert(!std::is_trivially_copyable_v<CopyNontrivial>);
static_assert(std::is_trivially_destructible_v<Noncopyable>);
static_assert(!std::is_trivially_destructible_v<void>);
static_assert(!std::is_trivially_destructible_v<Function>);
static_assert(!std::is_trivially_destructible_v<int[]>);
static_assert(!std::is_trivially_destructible_v<PrivateDtor>);
static_assert(!std::is_trivially_destructible_v<DeletedDtor>);
static_assert(!std::is_trivially_destructible_v<UserDtor>);
static_assert(!std::is_trivially_destructible_v<VirtualDtor>);
static_assert(!std::is_trivially_destructible_v<UserDtor[2]>);
static_assert(!std::is_trivially_destructible_v<std::string>);
static_assert(!std::is_trivially_destructible_v<std::vector<uint64_t>>);
static_assert(!std::is_trivially_destructible_v<std::unique_ptr<int>>);
static_assert(!std::is_trivially_destructible_v<Owns>);
static_assert(std::is_same<typename std::is_trivially_destructible<Plain>::type,
                           std::true_type>::value);
int main(){return 42;}
