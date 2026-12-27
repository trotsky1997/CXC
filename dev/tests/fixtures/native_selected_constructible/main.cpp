// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <utility>
#include <tuple>
using std::is_constructible;
using std::is_default_constructible;
using Fn=int();
using Arr=int[2];
using Unknown=int[];
static_assert(is_default_constructible<int>::value);
static_assert(is_default_constructible<const int>::value);
static_assert(is_default_constructible<volatile double>::value);
static_assert(is_default_constructible<int*>::value);
static_assert(is_default_constructible<Arr>::value);
static_assert(!is_default_constructible<Unknown>::value);
static_assert(!is_default_constructible<void>::value);
static_assert(!is_default_constructible<const void>::value);
static_assert(!is_default_constructible<Fn>::value);
static_assert(!is_default_constructible<int&>::value);
static_assert(!is_default_constructible<const int&&>::value);
static_assert(is_constructible<int,long>::value);
static_assert(!is_constructible<int,void>::value);
static_assert(!is_constructible<int,int,int>::value);
static_assert(is_constructible<int&,int&>::value);
static_assert(is_constructible<const int&,int>::value);
static_assert(!is_constructible<int&,const int&>::value);
static_assert(!is_constructible<int&,int>::value);
static_assert(is_constructible<Fn&,Fn>::value);
static_assert(!is_constructible<Fn,Fn>::value);
static_assert(!is_constructible<void,int>::value);
// Genuine C++20+ parenthesized array and aggregate initialization controls.
static_assert(is_constructible<Arr,int,int>::value);
static_assert(is_constructible<Arr,int>::value);
static_assert(!is_constructible<Arr,int,int,int>::value);
struct Aggregate { int a;double b; };
static_assert(is_default_constructible<Aggregate>::value);
static_assert(is_constructible<Aggregate,int,double>::value);
static_assert(is_constructible<Aggregate,int>::value);
static_assert(!is_constructible<Aggregate,int,double,int>::value);

struct ExplicitDefault { explicit ExplicitDefault(); };
struct DeletedDefault { DeletedDefault()=delete; };
struct PrivateDefault { private: PrivateDefault();friend struct Friend; };
struct Friend { static constexpr bool default_ok=is_default_constructible<PrivateDefault>::value; };
struct DefaultParameter { explicit DefaultParameter(int x=1); };
struct RequiresArg { explicit RequiresArg(int); };
struct DeletedArg { DeletedArg(int)=delete; };
struct PrivateArg { private: explicit PrivateArg(int); };
struct DeletedDtor { DeletedDtor();~DeletedDtor()=delete; };
struct PrivateDtor { PrivateDtor();private:~PrivateDtor(); };
struct DeletedMember { DeletedDefault member; };
struct Abstract { virtual void run()=0; };
struct NonCopy { NonCopy();NonCopy(const NonCopy&)=delete;NonCopy(NonCopy&&)=delete; };
struct ExplicitSource { explicit operator int() const; };
static_assert(is_default_constructible<ExplicitDefault>::value);
static_assert(!is_default_constructible<DeletedDefault>::value);
static_assert(!is_default_constructible<PrivateDefault>::value);
static_assert(!Friend::default_ok);
static_assert(is_default_constructible<DefaultParameter>::value);
static_assert(!is_default_constructible<RequiresArg>::value);
static_assert(is_constructible<RequiresArg,int>::value);
static_assert(!is_constructible<RequiresArg,int,int>::value);
static_assert(!is_constructible<DeletedArg,int>::value);
static_assert(!is_constructible<PrivateArg,int>::value);
static_assert(!is_default_constructible<DeletedDtor>::value);
static_assert(!is_default_constructible<PrivateDtor>::value);
static_assert(!is_default_constructible<DeletedMember>::value);
static_assert(!is_default_constructible<Abstract>::value);
static_assert(!is_constructible<NonCopy,const NonCopy&>::value);
static_assert(!is_constructible<NonCopy,NonCopy&&>::value);
static_assert(is_constructible<int,ExplicitSource>::value);
static_assert(!std::is_convertible<ExplicitSource,int>::value);

// Exact current vendor recursive pair/tuple default predicates.
namespace vendor_shape {
template<class...> struct conjunction:std::true_type{};
template<class B> struct conjunction<B>:B{};
template<class B,class... Rest> struct conjunction<B,Rest...>:
    std::conditional<static_cast<bool>(B::value),conjunction<Rest...>,B>::type{};
template<class T> struct defaulted:std::is_default_constructible<T>{};
template<class A,class B> struct defaulted<std::pair<A,B>>:conjunction<defaulted<A>,defaulted<B>>{};
template<class A,class B> struct defaulted<const std::pair<A,B>>:conjunction<defaulted<A>,defaulted<B>>{};
template<class... T> struct defaulted<std::tuple<T...>>:conjunction<defaulted<T>...>{};
template<class... T> struct defaulted<const std::tuple<T...>>:conjunction<defaulted<T>...>{};
template<class T,class... A> struct constructible:std::is_constructible<T,A...>{};
template<class A,class B> struct constructible<std::pair<A,B>>:defaulted<std::pair<A,B>>{};
template<class A,class B> struct constructible<const std::pair<A,B>>:defaulted<const std::pair<A,B>>{};
template<class... T> struct constructible<std::tuple<T...>>:defaulted<std::tuple<T...>>{};
template<class... T> struct constructible<const std::tuple<T...>>:defaulted<const std::tuple<T...>>{};
}
static_assert(vendor_shape::defaulted<std::pair<int,ExplicitDefault>>::value);
static_assert(!vendor_shape::defaulted<std::pair<int,RequiresArg>>::value);
static_assert(vendor_shape::defaulted<const std::pair<int,int>>::value);
static_assert(!vendor_shape::defaulted<const std::pair<int,DeletedDefault>>::value);
static_assert(vendor_shape::defaulted<std::tuple<>>::value);
static_assert(vendor_shape::defaulted<std::tuple<int,ExplicitDefault,int>>::value);
static_assert(!vendor_shape::defaulted<std::tuple<int,RequiresArg>>::value);
static_assert(!vendor_shape::defaulted<const std::tuple<int,DeletedDefault>>::value);
static_assert(vendor_shape::constructible<const std::tuple<int,long>>::value);
static_assert(!vendor_shape::constructible<std::pair<RequiresArg,int>>::value);
static_assert(vendor_shape::constructible<RequiresArg,int>::value);

int constructed=0,destroyed=0;
struct Counted {
    int value;
    Counted():value(7){++constructed;}
    explicit Counted(int a,int b):value(a+b){++constructed;}
    ~Counted() noexcept {++destroyed;}
};
static_assert(is_default_constructible<Counted>::value);
static_assert(is_constructible<Counted,int,int>::value);
static_assert(!is_constructible<Counted,int>::value);
// C++20 parenthesized bounded arithmetic array: copy-initialize supplied
// elements in order, value-initialize the remainder. No class-array claim.
using Trailing=int[3];
static_assert(is_constructible<Trailing,int>::value);
static_assert(is_constructible<Trailing,double,int>::value);
static_assert(is_constructible<Trailing,int,int,int>::value);
static_assert(!is_constructible<Trailing,int,int,int,int>::value);
static_assert(!is_constructible<Arr,ExplicitSource>::value);
int array_sequence=0;
double first_array_argument(){array_sequence=array_sequence*10+1;return 19.75;}
int second_array_argument(){array_sequence=array_sequence*10+2;return 23;}
// Flat aggregate members use ordinary copy-initialization, not braces;
// viable same-class copy/move constructors still use ordinary construction.
static_assert(is_constructible<Aggregate,double,int>::value);
static_assert(is_constructible<Aggregate,const Aggregate&>::value);
static_assert(is_constructible<Aggregate,Aggregate&&>::value);
int main(){
    if(constructed||destroyed)return 1;
    {
        Counted first;Counted second(19,23);
        if(constructed!=2||destroyed||first.value!=7||second.value!=42)return 2;
        Arr values(19,23);
        Aggregate a(42,1.25);
        if(values[0]+values[1]!=42||a.a!=42||a.b!=1.25)return 3;
    }
    if(constructed!=2||destroyed!=2)return 4;
    if(array_sequence!=0)return 5;
    Trailing omitted(42);
    if(omitted[0]!=42||omitted[1]!=0||omitted[2]!=0)return 6;
    Trailing sequenced(first_array_argument(),second_array_argument());
    if(array_sequence!=12||sequenced[0]!=19||sequenced[1]!=23||sequenced[2]!=0)return 7;
    array_sequence=0;
    Aggregate omitted_member(42);
    if(omitted_member.a!=42||omitted_member.b!=0.0)return 8;
    Aggregate ordered_members(first_array_argument(),second_array_argument());
    if(array_sequence!=12||ordered_members.a!=19||ordered_members.b!=23.0)return 9;
    Aggregate copied(ordered_members);
    Aggregate moved(static_cast<Aggregate&&>(ordered_members));
    if(copied.a!=19||copied.b!=23.0||moved.a!=19||moved.b!=23.0)return 10;
    return 42;
}
