// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native optional requires -ffreestanding"
#endif
#include <cstddef>
#include <cx/type_traits_core.hpp>
#include <cx/utility_core.hpp>
#include <cx/inline_object_slot.hpp>

namespace cx::rt::native_optional_detail {
template<class T> struct array_type : false_type {};
template<class T,std::size_t N> struct array_type<T[N]> : true_type {};
template<class T> struct array_type<T[]> : true_type {};
template<class T> union storage {
    unsigned char empty;
    T value;
    storage() noexcept : empty(0) {}
    ~storage() noexcept {}
};
}

namespace std {
struct nullopt_t {
    explicit constexpr nullopt_t(int) noexcept {}
};
inline constexpr nullopt_t nullopt{0};

// Scoped selected owning alternative, not full <optional>. The value
// owns a real typed lifetime within aligned union storage; a failed
// construction does not publish engagement. No arbitrary throwing move,
// throwing destructor, reference/array alternative or over-aligned owner.
template<class T> class optional {
    static_assert(!cx::rt::is_reference<T>::value &&
                  cx::rt::is_same<T,cx::rt::remove_cv_t<T>>::value &&
                  !cx::rt::is_same<T,nullopt_t>::value &&
                  !cx::rt::native_optional_detail::array_type<T>::value,
                  "selected optional requires an unqualified non-array object");
    static_assert(sizeof(T)<=64&&alignof(T)<=16,
                  "selected optional alternative exceeds bounded storage");
    static_assert(noexcept(T(cx::rt::declval<T&&>())) &&
                  noexcept(cx::rt::declval<T&>()=cx::rt::declval<T&&>()) &&
                  noexcept(cx::rt::declval<T&>().~T()),
                  "selected optional requires nonthrowing move/assignment/destruction");
    static_assert(requires(const T& source,T& destination){T(source);destination=source;},
                  "selected optional requires copy construction/assignment");
    cx::rt::native_optional_detail::storage<T> storage_;
    bool engaged_=false;
    T* ptr() noexcept {return __builtin_addressof(storage_.value);}
    const T* ptr() const noexcept {return __builtin_addressof(storage_.value);}
    void require_value() const noexcept {if(!engaged_)__builtin_trap();}
    template<class U> void construct(U&& source) {
        // The dummy lifetime can end when placement starts; on failure
        // no value lifetime exists and the engagement tag stays false.
        // The union destructor is inert until reset destroys a live T.
        ::new (cx::rt::inline_slot_detail::placement_address{ptr()})
            T(cx::rt::forward<U>(source));
        engaged_=true;
    }
public:
    using value_type=T;
    optional() noexcept=default;
    optional(nullopt_t) noexcept {}
    optional(const T& value){construct(value);}
    optional(T&& value) noexcept {construct(cx::rt::move(value));}
    optional(const optional& other){if(other.engaged_)construct(other.storage_.value);}
    optional(optional&& other) noexcept {
        if(other.engaged_)construct(cx::rt::move(other.storage_.value));
    }
    ~optional() noexcept {reset();}
    optional& operator=(nullopt_t) noexcept {reset();return *this;}
    optional& operator=(const optional& other) {
        if(this==&other)return *this;
        if(!other.engaged_)reset();
        else if(engaged_)storage_.value=other.storage_.value;
        else construct(other.storage_.value);
        // Engagement never changes on copy failure. If the contained
        // assignment throws, its own typed exception guarantee applies.
        return *this;
    }
    optional& operator=(optional&& other) noexcept {
        if(this==&other)return *this;
        if(!other.engaged_)reset();
        else if(engaged_)storage_.value=cx::rt::move(other.storage_.value);
        else construct(cx::rt::move(other.storage_.value));
        return *this;
    }
    void reset() noexcept {
        if(!engaged_)return;
        storage_.value.~T();
        engaged_=false;
        storage_.empty=0;
    }
    explicit operator bool() const noexcept {return engaged_;}
    bool has_value() const noexcept {return engaged_;}
    T& operator*() & noexcept {require_value();return storage_.value;}
    const T& operator*() const & noexcept {require_value();return storage_.value;}
    T&& operator*() && noexcept {require_value();return cx::rt::move(storage_.value);}
    const T&& operator*() const && noexcept {require_value();return cx::rt::move(storage_.value);}
    T* operator->() noexcept {require_value();return ptr();}
    const T* operator->() const noexcept {require_value();return ptr();}
    // value(), bad_optional_access, emplace/in_place, cross-type optional,
    // comparison/hash, monads and general constexpr ABI are not selected.
};
}
