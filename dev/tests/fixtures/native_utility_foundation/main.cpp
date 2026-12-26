// SPDX-License-Identifier: Apache-2.0
#include <cx/utility_core.hpp>
#include <cx/iterator_core.hpp>

using namespace cx::rt;

template<class T, class = void> struct has_type : false_type {};
template<class T> struct has_type<T,void_t<typename T::type>> : true_type {};

static_assert(integral_constant<int,42>::value == 42);
static_assert(true_type::value && !false_type::value);
static_assert(is_same<typename integral_constant<int,42>::value_type,int>::value);
static_assert(is_same<typename true_type::type,true_type>::value);
static_assert(is_same<type_identity_t<const int&>,const int&>::value);
static_assert(is_same<enable_if_t<true,int>,int>::value);
static_assert(!has_type<enable_if<false,int>>::value);
static_assert(has_type<enable_if<true,int>>::value);
static_assert(is_same<conditional_t<true,int,unsigned>,int>::value);
static_assert(is_same<conditional_t<false,int,unsigned>,unsigned>::value);
static_assert(!is_same<int,const int>::value);
static_assert(is_same<remove_reference_t<const int&>,const int>::value);
static_assert(is_same<remove_reference_t<int&&>,int>::value);
static_assert(is_same<remove_cv_t<const volatile unsigned>,unsigned>::value);
static_assert(is_same<remove_cvref_t<const volatile unsigned&>,unsigned>::value);
static_assert(is_const<const int>::value && !is_const<int>::value);
static_assert(is_lvalue_reference<int&>::value && !is_lvalue_reference<int&&>::value);
static_assert(is_rvalue_reference<int&&>::value && !is_rvalue_reference<int&>::value);
static_assert(is_reference<int&>::value && is_reference<int&&>::value && !is_reference<int>::value);
static_assert(is_pointer<const int* const>::value && !is_pointer<int&>::value);
static_assert(is_same<remove_pointer_t<const int* const>,const int>::value);
static_assert(is_same<remove_pointer_t<const int>,const int>::value);
static_assert(is_same<decltype(declval<int&>()),int&>::value);
static_assert(is_same<decltype(declval<int>()),int&&>::value);
static_assert(is_same<decltype(declval<const int&>()),const int&>::value);

struct ForwardCursor {
    using difference_type = decltype(static_cast<const char*>(nullptr)-static_cast<const char*>(nullptr));
    using value_type = int;
    using pointer = const int*;
    using reference = const int&;
    using iterator_category = forward_iterator_tag;
    const int* position;
    reference operator*() const noexcept { return *position; }
    ForwardCursor& operator++() noexcept { ++position; return *this; }
    bool operator!=(const ForwardCursor& other) const noexcept { return position != other.position; }
};

using CursorTraits = iterator_traits<ForwardCursor>;
using PointerTraits = iterator_traits<const int*>;
static_assert(is_same<CursorTraits::value_type,int>::value);
static_assert(is_same<CursorTraits::reference,const int&>::value);
static_assert(is_same<CursorTraits::pointer,const int*>::value);
static_assert(is_same<CursorTraits::iterator_category,forward_iterator_tag>::value);
static_assert(is_same<PointerTraits::value_type,int>::value);
static_assert(is_same<PointerTraits::reference,const int&>::value);
static_assert(is_same<PointerTraits::pointer,const int*>::value);
static_assert(is_same<PointerTraits::difference_type,CursorTraits::difference_type>::value);
static_assert(is_same<PointerTraits::iterator_category,random_access_iterator_tag>::value);
static_assert(is_same<pair<int,unsigned>::first_type,int>::value);
static_assert(is_same<pair<int,unsigned>::second_type,unsigned>::value);

int category(int& n) noexcept { n += 1; return 1; }
int category(int&& n) noexcept { n += 2; return 2; }

int main() {
    int n = 10;
    if (category(forward<int&>(n)) != 1 || n != 11) return 1;
    if (category(move(n)) != 2 || n != 13) return 2;
    if (category(forward<int>(n)) != 2 || n != 15) return 3;
    if (category(forward<int>(20)) != 2) return 4;

    pair<int,unsigned> a{42,7u};
    if (a.first != 42 || a.second != 7u) return 5;
    pair<unsigned,int> b{a.second,a.first};
    if (b.first != 7u || b.second != 42) return 6;

    int values[3] = {13,42,17};
    ForwardCursor f{values};
    CursorTraits::reference ref = *f;
    if (ref != 13) return 7;
    ++f;
    if (*f != 42 || f.position != values + 1) return 8;
    PointerTraits::pointer p = values;
    PointerTraits::difference_type count = (values + 3) - p;
    if (count != 3 || p[1] != 42) return 9;
    return 42;
}
