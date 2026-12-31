// SPDX-License-Identifier: Apache-2.0
#include <type_traits>
#include <utility>
#include <string>
#include <vector>
using std::is_assignable;
using std::is_move_assignable;
using std::is_copy_assignable;
using Arr=int[2];
using Unknown=int[];
using Fn=int();
using NoexceptFn=int() noexcept;
using QualifiedFn=int() const &;
enum class E:unsigned;
struct Member { int value; };

static_assert(is_assignable<int&,int>::value);
static_assert(is_assignable<int&,double>::value);
static_assert(is_assignable<volatile int&,int>::value);
static_assert(!is_assignable<const int&,int>::value);
static_assert(!is_assignable<int,int>::value);
static_assert(!is_assignable<int&&,int>::value);
static_assert(!is_assignable<int&,void>::value);
static_assert(!is_assignable<void,int>::value);
static_assert(is_assignable<int*&,decltype(nullptr)>::value);
static_assert(is_assignable<const int*&,int*>::value);
static_assert(!is_assignable<int*&,const int*>::value);
static_assert(is_assignable<int Member::*&,decltype(nullptr)>::value);
static_assert(!is_assignable<Arr&,Arr&>::value);
static_assert(!is_assignable<Unknown&,Unknown&>::value);
static_assert(!is_assignable<Fn&,Fn&>::value);
static_assert(!is_assignable<NoexceptFn&,NoexceptFn&>::value);
static_assert(!is_assignable<QualifiedFn,QualifiedFn>::value);
static_assert(is_copy_assignable<int>::value);
static_assert(is_move_assignable<int>::value);
static_assert(is_copy_assignable<int&>::value);
static_assert(is_move_assignable<int&>::value);
static_assert(is_copy_assignable<int&&>::value);
static_assert(is_move_assignable<int&&>::value);
static_assert(is_copy_assignable<volatile int>::value);
static_assert(is_move_assignable<volatile int>::value);
static_assert(!is_copy_assignable<const int>::value);
static_assert(!is_move_assignable<const volatile int>::value);
static_assert(!is_copy_assignable<const int&>::value);
static_assert(!is_move_assignable<const int&&>::value);
static_assert(is_copy_assignable<int*>::value);
static_assert(!is_move_assignable<int* const>::value);
static_assert(is_move_assignable<E>::value);
static_assert(is_copy_assignable<E>::value);
static_assert(!is_copy_assignable<void>::value);
static_assert(!is_move_assignable<void>::value);
static_assert(!is_copy_assignable<const void>::value);
static_assert(!is_move_assignable<volatile void>::value);
static_assert(!is_copy_assignable<const volatile void>::value);
static_assert(!is_move_assignable<const volatile void>::value);
static_assert(!is_copy_assignable<Fn>::value);
static_assert(!is_move_assignable<NoexceptFn>::value);
static_assert(!is_copy_assignable<QualifiedFn>::value);
static_assert(!is_move_assignable<QualifiedFn>::value);
static_assert(!is_copy_assignable<Fn&>::value);
static_assert(!is_move_assignable<Fn&&>::value);
static_assert(!is_copy_assignable<Arr>::value);
static_assert(!is_move_assignable<Arr>::value);
static_assert(!is_copy_assignable<Unknown>::value);
static_assert(!is_move_assignable<Unknown>::value);

struct CopyOnly { CopyOnly& operator=(const CopyOnly&); };
struct MoveOnly { MoveOnly& operator=(MoveOnly&&); };
struct DeletedMove {
    DeletedMove& operator=(const DeletedMove&);
    DeletedMove& operator=(DeletedMove&&)=delete;
};
struct DeletedCopy { DeletedCopy& operator=(const DeletedCopy&)=delete; };
struct PrivateAssign {
private: PrivateAssign& operator=(const PrivateAssign&);
friend struct Friend;
};
struct Friend { static constexpr bool assignable=is_copy_assignable<PrivateAssign>::value; };
struct ConstAssign { void operator=(const ConstAssign&) const; };
struct LvalueOnly { LvalueOnly& operator=(const LvalueOnly&) &; };
struct RvalueOnly { RvalueOnly& operator=(RvalueOnly&&) &&; };
struct ConstMember { const int value; };
struct RefMember { int& value; };
struct Source { operator int() const; };
struct ExplicitSource { explicit operator int() const; };
struct FromInt { void operator=(int); };
struct FromLong { void operator=(long); };
static_assert(is_copy_assignable<CopyOnly>::value);
static_assert(is_move_assignable<CopyOnly>::value);
static_assert(!is_copy_assignable<MoveOnly>::value);
static_assert(is_move_assignable<MoveOnly>::value);
static_assert(is_copy_assignable<DeletedMove>::value);
static_assert(!is_move_assignable<DeletedMove>::value);
static_assert(!is_copy_assignable<DeletedCopy>::value);
static_assert(!is_move_assignable<DeletedCopy>::value);
static_assert(!is_copy_assignable<PrivateAssign>::value);
static_assert(!Friend::assignable);
static_assert(is_copy_assignable<const ConstAssign>::value);
static_assert(is_move_assignable<const ConstAssign>::value);
static_assert(is_copy_assignable<LvalueOnly>::value);
static_assert(is_move_assignable<LvalueOnly>::value);
static_assert(!is_assignable<LvalueOnly,LvalueOnly>::value);
static_assert(is_assignable<RvalueOnly,RvalueOnly>::value);
static_assert(!is_copy_assignable<RvalueOnly>::value);
static_assert(!is_move_assignable<RvalueOnly>::value);
static_assert(!is_copy_assignable<ConstMember>::value);
static_assert(!is_move_assignable<RefMember>::value);
static_assert(is_assignable<int&,Source>::value);
static_assert(!is_assignable<int&,ExplicitSource>::value);
static_assert(is_assignable<FromInt&,int>::value);
static_assert(is_assignable<FromLong&,short>::value);
static_assert(is_assignable<std::string&,const std::string>::value);
static_assert(is_copy_assignable<std::string>::value);
static_assert(is_move_assignable<std::string>::value);
static_assert(is_assignable<std::vector<int>&,std::vector<int>>::value);
static_assert(is_copy_assignable<std::vector<int>>::value);
static_assert(is_move_assignable<std::vector<int>>::value);

// Exact assignment disjunction and default/element conditions used by
// actual vendor object/array conversion predicates (not a JSON facade).
namespace vendor_shape {
template<class T,class=void> struct object_compatible:std::false_type {};
template<class T> struct object_compatible<T,std::void_t<typename T::key_type,typename T::mapped_type>>:
    std::bool_constant<std::is_default_constructible<T>::value&&
        (std::is_move_assignable<T>::value||std::is_copy_assignable<T>::value)&&
        std::is_constructible<typename T::key_type,int>::value&&
        std::is_same<typename T::mapped_type,int>::value> {};
template<class T,class=void> struct array_compatible:std::false_type {};
template<class T> struct array_compatible<T,std::void_t<typename T::value_type>>:
    std::bool_constant<std::is_default_constructible<T>::value&&
        (std::is_move_assignable<T>::value||std::is_copy_assignable<T>::value)&&
        std::is_constructible<typename T::value_type,int>::value> {};
struct ObjectCopy { using key_type=int;using mapped_type=int;ObjectCopy& operator=(const ObjectCopy&); };
struct ObjectDeleted { using key_type=int;using mapped_type=int;ObjectDeleted& operator=(const ObjectDeleted&)=delete; };
struct ObjectWrong { using key_type=int;using mapped_type=long; };
struct ArrayMove { using value_type=int;ArrayMove& operator=(ArrayMove&&); };
struct ArrayDeleted { using value_type=int;ArrayDeleted& operator=(const ArrayDeleted&)=delete; };
}
static_assert(vendor_shape::object_compatible<vendor_shape::ObjectCopy>::value);
static_assert(!vendor_shape::object_compatible<vendor_shape::ObjectDeleted>::value);
static_assert(!vendor_shape::object_compatible<vendor_shape::ObjectWrong>::value);
static_assert(!vendor_shape::object_compatible<int>::value);
static_assert(vendor_shape::array_compatible<vendor_shape::ArrayMove>::value);
static_assert(!vendor_shape::array_compatible<vendor_shape::ArrayDeleted>::value);
static_assert(vendor_shape::array_compatible<std::vector<int>>::value);
static_assert(!vendor_shape::array_compatible<int>::value);
int copied=0,moved=0,converted=0;
struct Counted {
    int value;
    Counted& operator=(const Counted& other)& {++copied;value=other.value;return *this;}
    Counted& operator=(Counted&& other)& {++moved;value=other.value;other.value=0;return *this;}
};
struct RuntimeSource { int value;operator int() const {++converted;return value;} };
static_assert(is_copy_assignable<Counted>::value);
static_assert(is_move_assignable<Counted>::value);
static_assert(!is_assignable<Counted,Counted>::value);
static_assert(is_assignable<int&,RuntimeSource>::value);
int main(){
    if(copied||moved||converted)return 1;
    Counted a{0},b{19},c{23};
    Counted& result_copy=(a=b);
    if(&result_copy!=&a||a.value!=19||b.value!=19||copied!=1||moved!=0)return 2;
    Counted& result_move=(a=static_cast<Counted&&>(c));
    if(&result_move!=&a||a.value!=23||c.value!=0||copied!=1||moved!=1)return 3;
    int n=0;RuntimeSource source{19};n=source;
    if(n!=19||converted!=1)return 4;
    return a.value+n;
}
