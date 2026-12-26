// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <limits>
#include <new>
#include <type_traits>

namespace cxc::support {
// Actual typed default-initialized array owner for bitwise slot storage.
// No raw pointer adoption, uncounted borrow, arbitrary destructor or
// std::unique_ptr<T[]> facade. The true new[]/delete[] pair owns the
// entire declared extent, and access checks the counted live storage.
template<class T> class CountedArray {
    static_assert(std::is_trivially_copyable<T>::value &&
                  std::is_trivially_destructible<T>::value,
                  "counted slots require trivial copy and destruction");
    static_assert(alignof(T)<=16,"counted slots exceed selected allocation alignment");
    T* pointer_=nullptr;
    std::size_t count_=0;
public:
    static constexpr std::size_t maximum_count() noexcept {
        // Match the actual selected allocation extent guard; reserve
        // provider metadata before multiplication.
        return (static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max())-64)/sizeof(T);
    }
    CountedArray() noexcept=default;
    explicit CountedArray(std::size_t count) {
        if(count>maximum_count())throw std::bad_array_new_length{};
        if(count)pointer_=new T[count]; // preserve actual default initialization
        count_=count;
    }
    CountedArray(const CountedArray&)=delete;
    CountedArray& operator=(const CountedArray&)=delete;
    CountedArray(CountedArray&& other) noexcept:pointer_(other.pointer_),count_(other.count_) {
        other.pointer_=nullptr;other.count_=0;
    }
    CountedArray& operator=(CountedArray&& other) noexcept {
        if(this!=&other){CountedArray moved(static_cast<CountedArray&&>(other));swap(moved);}
        return *this;
    }
    ~CountedArray() noexcept {delete[] pointer_;}
    void swap(CountedArray& other) noexcept {
        T* p=pointer_;pointer_=other.pointer_;other.pointer_=p;
        const std::size_t n=count_;count_=other.count_;other.count_=n;
    }
    void reset() noexcept {CountedArray empty;swap(empty);}
    std::size_t size() const noexcept {return count_;}
    T& operator[](std::size_t index) noexcept {
        if(index>=count_)__builtin_trap();
        return pointer_[index];
    }
    const T& operator[](std::size_t index) const noexcept {
        if(index>=count_)__builtin_trap();
        return pointer_[index];
    }
};
}
