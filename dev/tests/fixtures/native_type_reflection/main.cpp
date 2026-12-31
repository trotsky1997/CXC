// SPDX-License-Identifier: Apache-2.0
#include <meta>
#if defined(__cpp_impl_reflection) || defined(__cpp_lib_reflection) || !defined(__CX_META_TYPE_REFLECTION__)
#error "the selected header supplies only type reflection"
#endif
#define REFLECT(T) ^^T
#define JOIN(X,Y) X##Y
static_assert(REFLECT(int) == JOIN(^,^) int);
static_assert((12 ^ 10) == 6);
constexpr auto check = []{ int x=3; x^=6; return x==5; };
static_assert(check());
template<class T> struct Box { };
struct Fwd;
struct A {};
struct B {};
enum class C {};
namespace Q { struct A {}; }
static_assert(std::meta::is_type(^^int));
static_assert(^^Fwd != ^^int);
static_assert(^^A != ^^Q::A);
static_assert(^^A != ^^B);
static_assert(^^C != ^^A);
static_assert(^^int != ^^unsigned);
static_assert(^^int == ^^signed int);
static_assert(^^int != ^^const int);
static_assert(^^int != ^^int &);
static_assert(^^int != ^^int*);
static_assert(^^int[3] != ^^int[2]);
static_assert(^^int(double) != ^^int(float));
static_assert(^^Box<int> != ^^Box<float>);
static_assert(!std::meta::is_type(std::meta::info{}));
constexpr auto t = ^^A;
static_assert(t == ^^A);
template<class T> consteval auto id(){return ^^T;}
static_assert(id<int>() == ^^int);
using Alias = int;
static_assert(^^Alias* == ^^int*);
int main() {return std::meta::is_type(^^int) ? 42 : 1;}
