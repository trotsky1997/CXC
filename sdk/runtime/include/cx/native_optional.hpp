// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native optional requires -ffreestanding"
#endif
#include <cstddef>
#include <cx/type_traits_core.hpp>
#include <utility>
#include <cx/inline_object_slot.hpp>
#if defined(__cpp_exceptions)
#include <cx/native_exception_base.hpp>
#endif

namespace std { template<class T> class optional; }
namespace cx::rt::native_optional_detail {
template<class T> struct owner_type : false_type {};
template<class T> struct owner_type<std::optional<T>> : true_type {};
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
#if defined(__cpp_exceptions)
class bad_optional_access : public exception {
public:
    bad_optional_access() noexcept=default;
    const char* what() const noexcept override {return "bad optional access";}
};
#endif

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
                  !cx::rt::is_same<T,in_place_t>::value &&
                  !cx::rt::native_optional_detail::array_type<T>::value,
                  "selected optional requires an unqualified non-array object");
    static_assert(sizeof(T)<=1024&&alignof(T)<=16,
                  "selected optional alternative exceeds bounded storage");
    // An immobile alternative such as stop_callback can be built in its
    // final slot. Never promise a copy or move operation its type lacks.
    static constexpr bool movable = __is_constructible(T,T&&);
    static constexpr bool copyable = __is_constructible(T,const T&);
    static constexpr bool move_assignable = __is_assignable(T&,T&&);
    static constexpr bool copy_assignable = __is_assignable(T&,const T&);
    static_assert((!movable || __is_nothrow_constructible(T,T&&)) &&
                  (!movable || !move_assignable || __is_nothrow_assignable(T&,T&&)) &&
                  __is_nothrow_destructible(T),
                  "selected optional requires nonthrowing move/assignment/destruction");
    cx::rt::native_optional_detail::storage<T> storage_;
    bool engaged_=false;
    T* ptr() noexcept {return __builtin_addressof(storage_.value);}
    const T* ptr() const noexcept {return __builtin_addressof(storage_.value);}
    void require_value() const noexcept {if(!engaged_)__builtin_trap();}
    template<class... Args> void construct(Args&&... args) {
        // The dummy lifetime can end when placement starts; on failure
        // no value lifetime exists and the engagement tag stays false.
        // The union destructor is inert until reset destroys a live T.
        ::new (cx::rt::inline_slot_detail::placement_address{ptr()})
            T(cx::rt::forward<Args>(args)...);
        engaged_=true;
    }
public:
    using value_type=T;
    optional() noexcept=default;
    optional(nullopt_t) noexcept {}
    template<class... Args> requires (__is_constructible(T,Args...))
    explicit optional(in_place_t,Args&&... args) {
        construct(cx::rt::forward<Args>(args)...);
    }
    optional(const T& value) requires (copyable) {construct(value);}
    optional(T&& value) noexcept requires (movable) {construct(cx::rt::move(value));}
    // Build T in its final slot, including borrowed views into an lvalue.
    // Leave same-type copy/move, in_place and nullopt to their own overloads.
    template<class U> requires (
        !cx::rt::native_optional_detail::owner_type<cx::rt::remove_cvref_t<U>>::value &&
        !cx::rt::is_same<cx::rt::remove_cvref_t<U>,T>::value &&
        !cx::rt::is_same<cx::rt::remove_cvref_t<U>,in_place_t>::value &&
        !cx::rt::is_same<cx::rt::remove_cvref_t<U>,nullopt_t>::value &&
        __is_constructible(T,U&&))
    explicit(!__is_convertible(U&&,T)) optional(U&& value)
        noexcept(__is_nothrow_constructible(T,U&&)) {
        construct(cx::rt::forward<U>(value));
    }
    optional(const optional& other) requires (copyable) {if(other.engaged_)construct(other.storage_.value);}
    optional(optional&& other) noexcept requires (movable) {
        if(other.engaged_)construct(cx::rt::move(other.storage_.value));
    }
    ~optional() noexcept {reset();}
    optional& operator=(nullopt_t) noexcept {reset();return *this;}
    optional& operator=(const optional& other) requires (copyable && copy_assignable) {
        if(this==&other)return *this;
        if(!other.engaged_)reset();
        else if(engaged_)storage_.value=other.storage_.value;
        else construct(other.storage_.value);
        // Engagement never changes on copy failure. If the contained
        // assignment throws, its own typed exception guarantee applies.
        return *this;
    }
    optional& operator=(optional&& other) noexcept requires (movable && move_assignable) {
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
    template<class... Args> requires (__is_constructible(T,Args...))
    T& emplace(Args&&... args) {
        reset();
        construct(cx::rt::forward<Args>(args)...);
        return storage_.value;
    }
    explicit operator bool() const noexcept {return engaged_;}
    bool has_value() const noexcept {return engaged_;}
    T& operator*() & noexcept {require_value();return storage_.value;}
    const T& operator*() const & noexcept {require_value();return storage_.value;}
    T&& operator*() && noexcept {require_value();return cx::rt::move(storage_.value);}
    const T&& operator*() const && noexcept {require_value();return cx::rt::move(storage_.value);}
    T* operator->() noexcept {require_value();return ptr();}
    const T* operator->() const noexcept {require_value();return ptr();}
    friend bool operator==(const optional& left,const optional& right)
        requires requires(const T& a,const T& b) { static_cast<bool>(a==b); } {
        return left.engaged_==right.engaged_ &&
               (!left.engaged_ || static_cast<bool>(left.storage_.value==right.storage_.value));
    }
    friend bool operator<(const optional& left,const optional& right)
        requires requires(const T& a,const T& b) { static_cast<bool>(a<b); } {
        return right.engaged_ && (!left.engaged_ ||
               static_cast<bool>(left.storage_.value<right.storage_.value));
    }
    friend bool operator>(const optional& left,const optional& right)
        requires requires(const T& a,const T& b) { static_cast<bool>(a>b); } {
        return left.engaged_ && (!right.engaged_ ||
               static_cast<bool>(left.storage_.value>right.storage_.value));
    }
    friend bool operator<=(const optional& left,const optional& right)
        requires requires(const T& a,const T& b) { static_cast<bool>(a<=b); } {
        return !left.engaged_ || (right.engaged_ &&
               static_cast<bool>(left.storage_.value<=right.storage_.value));
    }
    friend bool operator>=(const optional& left,const optional& right)
        requires requires(const T& a,const T& b) { static_cast<bool>(a>=b); } {
        return !right.engaged_ || (left.engaged_ &&
               static_cast<bool>(left.storage_.value>=right.storage_.value));
    }
    friend bool operator==(const optional& source,nullopt_t) noexcept {
        return !source.has_value();
    }
#if defined(__cpp_exceptions)
    T& value() & {
        if(!engaged_)throw bad_optional_access();
        return storage_.value;
    }
    const T& value() const & {
        if(!engaged_)throw bad_optional_access();
        return storage_.value;
    }
    T&& value() && {
        if(!engaged_)throw bad_optional_access();
        return cx::rt::move(storage_.value);
    }
    const T&& value() const && {
        if(!engaged_)throw bad_optional_access();
        return cx::rt::move(storage_.value);
    }
#endif
    template<class U> requires (copyable && __is_convertible(U&&,T))
    T value_or(U&& fallback) const & {
        if(engaged_)return storage_.value;
        return static_cast<T>(cx::rt::forward<U>(fallback));
    }
    template<class U> requires (movable && __is_convertible(U&&,T))
    T value_or(U&& fallback) && {
        if(engaged_)return cx::rt::move(storage_.value);
        return static_cast<T>(cx::rt::forward<U>(fallback));
    }

    // Cross-type optional owners, hash, monads and general constexpr ABI
    // remain outside this selected surface.
};

// Integral descriptors also occur inside immediate functions. Keep their
// copy, move and destruction trivial. No placement construction, allocation
// or user-defined lifetime operation is needed for an integral value.
template<class T> requires (__is_integral(T) && cx::rt::is_same<T,cx::rt::remove_cv_t<T>>::value)
class optional<T> {
    T data_{};
    bool engaged_=false;
    constexpr void check() const noexcept { if (!engaged_) __builtin_trap(); }
#if defined(__cpp_exceptions)
    constexpr void require() const { if (!engaged_) throw bad_optional_access(); }
#endif
public:
    using value_type=T;
    constexpr optional() noexcept=default;
    constexpr optional(nullopt_t) noexcept {}
    template<class... Args> requires (__is_constructible(T,Args...))
    constexpr explicit optional(in_place_t,Args&&... args)
        noexcept(__is_nothrow_constructible(T,Args...))
        : data_(cx::rt::forward<Args>(args)...),engaged_(true) {}
    template<class U> requires (
        !cx::rt::native_optional_detail::owner_type<cx::rt::remove_cvref_t<U>>::value &&
        !cx::rt::is_same<cx::rt::remove_cvref_t<U>,nullopt_t>::value &&
        !cx::rt::is_same<cx::rt::remove_cvref_t<U>,in_place_t>::value && __is_constructible(T,U&&))
    constexpr explicit(!__is_convertible(U&&,T)) optional(U&& value)
        noexcept(__is_nothrow_constructible(T,U&&))
        : data_(cx::rt::forward<U>(value)),engaged_(true) {}
    constexpr optional& operator=(nullopt_t) noexcept { reset();return *this; }
    constexpr void reset() noexcept { engaged_=false;data_=T{}; }
    template<class... Args> requires (__is_constructible(T,Args...))
    constexpr T& emplace(Args&&... args) {
        reset();
        data_=T(cx::rt::forward<Args>(args)...);
        engaged_=true;
        return data_;
    }
    constexpr explicit operator bool() const noexcept { return engaged_; }
    constexpr bool has_value() const noexcept { return engaged_; }
    constexpr T& operator*() & noexcept { check();return data_; }
    constexpr const T& operator*() const & noexcept { check();return data_; }
    constexpr T&& operator*() && noexcept { check();return static_cast<T&&>(data_); }
    constexpr const T&& operator*() const && noexcept { check();return static_cast<const T&&>(data_); }
    constexpr T* operator->() noexcept { check();return &data_; }
    constexpr const T* operator->() const noexcept { check();return &data_; }
#if defined(__cpp_exceptions)
    constexpr T& value() & { require();return data_; }
    constexpr const T& value() const & { require();return data_; }
    constexpr T&& value() && { require();return static_cast<T&&>(data_); }
    constexpr const T&& value() const && { require();return static_cast<const T&&>(data_); }
#endif
    template<class U> requires (__is_convertible(U&&,T))
    constexpr T value_or(U&& other) const {
        return engaged_?data_:static_cast<T>(cx::rt::forward<U>(other));
    }
    friend constexpr bool operator==(const optional& a,const optional& b) noexcept {
        return a.engaged_==b.engaged_ && (!a.engaged_ || a.data_==b.data_);
    }
    friend constexpr bool operator==(const optional& a,nullopt_t) noexcept { return !a.engaged_; }
    friend constexpr bool operator<(const optional& a,const optional& b) noexcept {
        return b.engaged_ && (!a.engaged_ || a.data_<b.data_);
    }
    friend constexpr bool operator>(const optional& a,const optional& b) noexcept { return b<a; }
    friend constexpr bool operator<=(const optional& a,const optional& b) noexcept { return !(b<a); }
    friend constexpr bool operator>=(const optional& a,const optional& b) noexcept { return !(a<b); }
};

// Compare an engaged value directly. A converting optional constructor
// would otherwise compete with conversion of the whole optional to U.
// Preserve the direction of asymmetric value comparisons. Keep optional
// and nullopt comparisons on their own overloads.
template<class T,class U>
    requires (!cx::rt::native_optional_detail::owner_type<U>::value &&
              !cx::rt::is_same<U,nullopt_t>::value &&
              __is_convertible(decltype(cx::rt::declval<const T&>()==cx::rt::declval<const U&>()),bool))
constexpr bool operator==(const optional<T>& value,const U& other) {
    return value.has_value() && static_cast<bool>(*value==other);
}
template<class T,class U>
    requires (!cx::rt::native_optional_detail::owner_type<U>::value &&
              !cx::rt::is_same<U,nullopt_t>::value &&
              __is_convertible(decltype(cx::rt::declval<const U&>()==cx::rt::declval<const T&>()),bool))
constexpr bool operator==(const U& other,const optional<T>& value) {
    return value.has_value() && static_cast<bool>(other==*value);
}
}
