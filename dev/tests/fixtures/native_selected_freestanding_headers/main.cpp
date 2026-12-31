// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <type_traits>
#include <utility>
#include <iterator>

static_assert(std::integral_constant<int,42>::value == 42);
static_assert(std::bool_constant<true>::value && !std::false_type::value);
static_assert(std::is_same<std::true_type,std::bool_constant<true>>::value);
static_assert(std::is_same<std::type_identity_t<int>,int>::value);
static_assert(std::is_same<std::enable_if_t<true,int>,int>::value);
static_assert(std::is_same<std::conditional_t<false,unsigned,int>,int>::value);
static_assert(std::is_same<std::remove_reference_t<int&>,int>::value);
static_assert(std::is_same<std::remove_cv_t<const volatile int>,int>::value);
static_assert(std::is_same<std::remove_cvref_t<const int&>,int>::value);
static_assert(std::is_const<const int>::value && std::is_lvalue_reference<int&>::value);
static_assert(std::is_rvalue_reference<int&&>::value && std::is_reference<int&>::value);
static_assert(std::is_pointer<const int*>::value);
static_assert(std::is_same<std::remove_pointer_t<const int*>,const int>::value);
static_assert(std::is_same<decltype(std::declval<int&>()),int&>::value);
static_assert(std::is_same<std::pair<int,unsigned>::second_type,unsigned>::value);
static_assert(std::is_same<std::iterator_traits<const int*>::value_type,int>::value);
static_assert(std::is_same<std::iterator_traits<const int*>::iterator_category,
                           std::random_access_iterator_tag>::value);

struct Equal {
    int value;
    bool operator()(int n) const noexcept { return n == value; }
};
struct Less {
    int value;
    bool operator()(int n) const noexcept { return n < value; }
};
struct Before {
    bool operator()(int a,int b) const noexcept { return a < b; }
};
struct Double {
    int* calls;
    int operator()(int v) const noexcept { ++*calls; return 2*v; }
};

int category(int&) noexcept { return 1; }
int category(int&&) noexcept { return 2; }

int main() {
    int values[5] = {1,2,2,7,9};
    Equal equal{2};
    Less less{10};
    if (std::find(values,values + 5,2) != values + 1) return 1;
    if (std::find_if(values,values + 5,equal) != values + 1) return 2;
    if (!std::all_of(values,values + 5,less) || std::none_of(values,values + 5,equal)) return 3;
    int target[5] = {0,0,0,0,0};
    if (std::copy(values,values + 5,target) != target + 5 || target[3] != 7) return 4;
    std::fill(target + 1,target + 4,42);
    if (target[0] != 1 || target[1] != 42 || target[3] != 42 || target[4] != 9) return 5;
    int calls = 0;
    Double twice{&calls};
    if (std::transform(values,values + 5,target,twice) != target + 5 ||
        calls != 5 || target[0] != 2 || target[4] != 18) return 6;
    std::reverse(target,target + 5);
    if (target[0] != 18 || target[1] != 14 || target[3] != 4 || target[4] != 2) return 7;
    Before before{};
    if (std::lower_bound(values,values + 5,2,before) != values + 1) return 8;
    if (!std::binary_search(values,values + 5,7) ||
        std::binary_search(values,values + 5,8,before)) return 9;
    if (std::remove(values,values + 5,2) != values + 3 ||
        values[0] != 1 || values[1] != 7 || values[2] != 9) return 10;
    std::pair<int,unsigned> p{42,7u};
    if (p.first != 42 || category(std::move(p.first)) != 2 ||
        category(std::forward<int&>(p.first)) != 1 || p.second != 7u) return 11;
    std::iterator_traits<const int*>::pointer probe = target;
    std::iterator_traits<const int*>::difference_type count = (target + 5)-probe;
    if (count != 5 || *probe != 18) return 12;
    return 42;
}
