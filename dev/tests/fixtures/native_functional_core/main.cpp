// SPDX-License-Identifier: Apache-2.0
#include <cx/functional_core.hpp>

struct Key {
    int value;
};
bool operator<(const Key& a, int b) noexcept { return a.value < b; }
bool operator<(int a, const Key& b) noexcept { return a < b.value; }
bool operator==(const Key& a, int b) noexcept { return a.value == b; }
bool operator==(int a, const Key& b) noexcept { return a == b.value; }

int add(int a,int b) noexcept { return a+b; }
int& same(int& n) noexcept { return n; }
int category(int& n) noexcept { ++n; return 1; }
int category(int&& n) noexcept { n += 2; return 2; }

struct Accumulate {
    int sum;
    int calls;
    int operator()(int a,int b) noexcept {
        ++calls; sum += a+b; return sum;
    }
    // The reference wrapper must use actual object address, not this overload.
    Accumulate* operator&() noexcept { return nullptr; }
};

using namespace cx::rt;
static_assert(is_same<less<>::is_transparent,void>::value);
static_assert(is_same<equal_to<>::is_transparent,void>::value);
static_assert(is_same<reference_wrapper<int>::type,int>::value);
static_assert(is_same<decltype(invoke(same,declval<int&>())),int&>::value);

int main() {
    less<int> typed_less{};
    equal_to<int> typed_equal{};
    if (!typed_less(2,7) || typed_less(7,2) || typed_less(2,2)) return 1;
    if (!typed_equal(3,3) || typed_equal(3,4)) return 2;

    less<> transparent_less{};
    equal_to<> transparent_equal{};
    Key key{7};
    if (!transparent_less(key,8) || !transparent_less(6,key) ||
        transparent_less(key,7) || !transparent_less(6u,7u)) return 3;
    if (!transparent_equal(key,7) || !transparent_equal(7,key) ||
        transparent_equal(key,8) || !transparent_equal(7u,7u)) return 4;

    if (invoke(add,19,23) != 42) return 5;
    int (*function)(int,int) noexcept = add;
    if (invoke(function,17,25) != 42) return 6;
    int scalar = 10;
    invoke(same,scalar) = 42;
    if (scalar != 42) return 7;

    reference_wrapper<int> borrowed = ref(scalar);
    borrowed.get() = 21;
    if (scalar != 21 || __builtin_addressof(borrowed.get()) != &scalar) return 8;
    reference_wrapper<const int> observed = cref(scalar);
    if (observed.get() != 21) return 9;

    int other = 17;
    borrowed = ref(other);
    borrowed.get() = 42;
    if (other != 42 || scalar != 21) return 10;
    Accumulate accum{0,0};
    reference_wrapper<Accumulate> callback = ref(accum);
    if (__builtin_addressof(callback.get()) != __builtin_addressof(accum) ||
        (&accum) != nullptr) return 11;
    if (callback(19,23) != 42 || accum.calls != 1 || accum.sum != 42) return 12;
    if (invoke(callback,2,3) != 47 || accum.calls != 2 || accum.sum != 47) return 13;
    if (invoke(accum,5,1) != 53 || accum.calls != 3 || accum.sum != 53) return 14;

    int state = 4;
    if (invoke(static_cast<int(*)(int&) noexcept>(category),state) != 1 || state != 5) return 15;
    if (invoke(static_cast<int(*)(int&&) noexcept>(category),move(state)) != 2 || state != 7) return 16;
    return 42;
}
