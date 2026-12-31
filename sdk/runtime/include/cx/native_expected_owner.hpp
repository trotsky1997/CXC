// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_expected.hpp>
#include <cx/native_placement_new.hpp>

namespace cx::rt::native_expected_detail {
template<class T> struct unexpected_type : false_type {};
template<class E> struct unexpected_type<std::unexpected<E>> : true_type {};

template<class T, bool allow_fallible_move=false> struct owned_alternative {
    static_assert(__is_object(T) && !__is_array(T) && is_same<T,remove_cv_t<T>>::value &&
                  !unexpected_type<T>::value,
                  "selected expected requires an unqualified non-array object");
    static_assert(alignof(T)<=16 && __is_nothrow_destructible(T),
                  "selected expected needs supported alignment and nonthrowing destruction");
    static_assert(__is_nothrow_constructible(T,T&&) ||
                  (allow_fallible_move && __is_constructible(T,T&&) && __is_constructible(T,const T&)),
                  "selected expected needs nonthrowing transfer or a copyable value and restorable error");
    static constexpr bool valid=true;
};

// Keep the standalone, no-exception primary and its fixed storage budget.
// The combined runtime can use full-size storage for wider records.
template<class T> concept needs_owner = !__is_trivially_copyable(T) || sizeof(T)>64;
}

namespace std {
// Leave the trivial implementation and its special members unchanged.
template<class E> requires cx::rt::native_expected_detail::needs_owner<E>
class unexpected<E> {
    static_assert(cx::rt::native_expected_detail::owned_alternative<E>::valid);
    E error_;
public:
    explicit unexpected(const E& e) noexcept(__is_nothrow_constructible(E,const E&))
        requires (__is_constructible(E,const E&)) : error_(e) {}
    explicit unexpected(E&& e) noexcept : error_(static_cast<E&&>(e)) {}
    E& error() & noexcept { return error_; }
    const E& error() const & noexcept { return error_; }
    E&& error() && noexcept { return static_cast<E&&>(error_); }
    const E&& error() const && noexcept { return static_cast<const E&&>(error_); }
};
}

namespace cx::rt::native_expected_detail {
struct empty_success {};
template<class T,class E> union owned_storage {
    unsigned char empty;
    T value;
    E error;
    owned_storage() noexcept : empty(0) {}
    ~owned_storage() noexcept {}
};

// All constructors publish exactly one live alternative. A failed
// construction only unwinds the inert storage, never an inactive member.
template<class T,class E> class owner {
    static_assert(owned_alternative<T,true>::valid && owned_alternative<E>::valid);
    owned_storage<T,E> data_;
    bool has_;
    void destroy() noexcept {
        if (has_) data_.value.~T();
        else data_.error.~E();
    }
    template<class U> void put_value(U&& x) noexcept(__is_nothrow_constructible(T,U&&)) {
        ::new (static_cast<void*>(__builtin_addressof(data_.value))) T(static_cast<U&&>(x));
        has_=true;
    }
    template<class U> void put_error(U&& x) noexcept(__is_nothrow_constructible(E,U&&)) {
        ::new (static_cast<void*>(__builtin_addressof(data_.error))) E(static_cast<U&&>(x));
        has_=false;
    }
    // Only entered while the error member is alive. Never publish a
    // value unless construction succeeds. E always has a nonthrowing move.
    template<class U> void replace_error(U&& x) noexcept(__is_nothrow_constructible(T,U&&)) {
        if constexpr (__is_nothrow_constructible(T,U&&)) {
            destroy();
            put_value(static_cast<U&&>(x));
        } else if constexpr (__is_nothrow_constructible(T,T&&)) {
            T staged(static_cast<U&&>(x));
            destroy();
            put_value(static_cast<T&&>(staged));
        } else {
            E backup(static_cast<E&&>(data_.error));
            destroy();
            try {
                put_value(static_cast<U&&>(x));
            } catch (...) {
                put_error(static_cast<E&&>(backup));
                throw;
            }
        }
    }
public:
    owner() noexcept(__is_nothrow_constructible(T)) requires (__is_constructible(T)) {
        ::new (static_cast<void*>(__builtin_addressof(data_.value))) T();
        has_=true;
    }
    explicit owner(const T& x) noexcept(__is_nothrow_constructible(T,const T&)) { put_value(x); }
    explicit owner(T&& x) noexcept(__is_nothrow_constructible(T,T&&)) { put_value(static_cast<T&&>(x)); }
    template<class G> explicit owner(const std::unexpected<G>& x) noexcept(__is_nothrow_constructible(E,const G&)) {
        put_error(x.error());
    }
    template<class G> explicit owner(std::unexpected<G>&& x) noexcept(__is_nothrow_constructible(E,G&&)) {
        put_error(static_cast<G&&>(x.error()));
    }
    template<class G> explicit owner(const std::expected<T,G>& x)
        noexcept(__is_nothrow_constructible(T,const T&) && __is_nothrow_constructible(E,const G&)) {
        if (x.has_value()) put_value(*x);
        else put_error(x.error());
    }
    template<class G> explicit owner(std::expected<T,G>&& x)
        noexcept(__is_nothrow_constructible(T,T&&) && __is_nothrow_constructible(E,G&&)) {
        if (x.has_value()) put_value(static_cast<T&&>(*x));
        else put_error(static_cast<G&&>(x.error()));
    }
    owner(const owner& source)
        noexcept(__is_nothrow_constructible(T,const T&) && __is_nothrow_constructible(E,const E&))
        requires (__is_constructible(T,const T&) && __is_constructible(E,const E&)) {
        if (source.has_) put_value(source.data_.value);
        else put_error(source.data_.error);
    }
    owner(owner&& source) noexcept(__is_nothrow_constructible(T,T&&)) {
        if (source.has_) put_value(static_cast<T&&>(source.data_.value));
        else put_error(static_cast<E&&>(source.data_.error));
    }
    ~owner() noexcept { destroy(); }
    owner& operator=(const owner& source)
        requires (__is_constructible(T,const T&) && __is_constructible(E,const E&) &&
                  __is_assignable(T&,const T&) && __is_assignable(E&,const E&)) {
        if (this==&source) return *this;
        if (has_==source.has_) {
            if (has_) data_.value=source.data_.value;
            else data_.error=source.data_.error;
        } else if (source.has_) {
            replace_error(source.data_.value);
        } else {
            E staged(source.data_.error);
            destroy();
            put_error(static_cast<E&&>(staged));
        }
        return *this;
    }
    owner& operator=(owner&& source)
        noexcept(__is_nothrow_constructible(T,T&&) &&
                 __is_nothrow_assignable(T&,T&&) && __is_nothrow_assignable(E&,E&&))
        requires (__is_assignable(T&,T&&) && __is_assignable(E&,E&&)) {
        if (this==&source) return *this;
        if (has_==source.has_) {
            if (has_) data_.value=static_cast<T&&>(source.data_.value);
            else data_.error=static_cast<E&&>(source.data_.error);
        } else if (source.has_) {
            replace_error(static_cast<T&&>(source.data_.value));
        } else {
            destroy();
            put_error(static_cast<E&&>(source.data_.error));
        }
        return *this;
    }
    bool has_value() const noexcept { return has_; }
    T& value() noexcept { if (!has_) __builtin_trap(); return data_.value; }
    const T& value() const noexcept { if (!has_) __builtin_trap(); return data_.value; }
    E& error() noexcept { if (has_) __builtin_trap(); return data_.error; }
    const E& error() const noexcept { if (has_) __builtin_trap(); return data_.error; }
};
}

namespace std {
template<class T,class E>
    requires (!cx::rt::is_same<T,void>::value && (cx::rt::native_expected_detail::needs_owner<T> ||
                                                  cx::rt::native_expected_detail::needs_owner<E>))
class expected<T,E> {
    cx::rt::native_expected_detail::owner<T,E> storage_;
    // Preserve both the callable and alternative categories. The selected
    // Native invoke profile admits direct callables.
    template<class Self,class F> static auto map_error(Self&& self,F&& fn) {
        using G=cx::rt::remove_cv_t<decltype(static_cast<F&&>(fn)(static_cast<Self&&>(self).error()))>;
        using R=expected<T,G>;
        if (self.has_value()) return R(*static_cast<Self&&>(self));
        return R(unexpected<G>(static_cast<F&&>(fn)(static_cast<Self&&>(self).error())));
    }
public:
    using value_type=T;
    using error_type=E;
    using unexpected_type=unexpected<E>;
    expected() noexcept(__is_nothrow_constructible(T)) requires (__is_constructible(T)) : storage_() {}
    expected(const T& x) noexcept(__is_nothrow_constructible(T,const T&))
        requires (__is_constructible(T,const T&)) : storage_(x) {}
    expected(T&& x) noexcept(__is_nothrow_constructible(T,T&&)) : storage_(static_cast<T&&>(x)) {}
    // The successful payload has the same type. A different error owner
    // is built only on the failure path, preserving its explicitness.
    template<class G> requires (!cx::rt::is_same<E,G>::value &&
        __is_constructible(T,const T&) && __is_constructible(E,const G&) &&
        (cx::rt::is_same<T,bool>::value || !__is_constructible(T,const expected<T,G>&)))
    explicit(!__is_convertible(const G&,E)) expected(const expected<T,G>& x)
        noexcept(__is_nothrow_constructible(T,const T&) && __is_nothrow_constructible(E,const G&))
        : storage_(x) {}
    template<class G> requires (!cx::rt::is_same<E,G>::value &&
        __is_constructible(T,T&&) && __is_constructible(E,G&&) &&
        (cx::rt::is_same<T,bool>::value || !__is_constructible(T,expected<T,G>&&)))
    explicit(!__is_convertible(G&&,E)) expected(expected<T,G>&& x)
        noexcept(__is_nothrow_constructible(T,T&&) && __is_nothrow_constructible(E,G&&))
        : storage_(static_cast<expected<T,G>&&>(x)) {}
    template<class G> requires (__is_constructible(E,const G&))
    explicit(!__is_convertible(const G&,E)) expected(const unexpected<G>& x)
        noexcept(__is_nothrow_constructible(E,const G&)) : storage_(x) {}
    template<class G> requires (__is_constructible(E,G&&))
    explicit(!__is_convertible(G&&,E)) expected(unexpected<G>&& x)
        noexcept(__is_nothrow_constructible(E,G&&)) : storage_(static_cast<unexpected<G>&&>(x)) {}
    bool has_value() const noexcept { return storage_.has_value(); }
    explicit operator bool() const noexcept { return has_value(); }
    T& value() & requires (__is_constructible(E,const E&)) {
        if(!has_value())throw bad_expected_access<E>(storage_.error());
        return storage_.value();
    }
    const T& value() const & requires (__is_constructible(E,const E&)) {
        if(!has_value())throw bad_expected_access<E>(storage_.error());
        return storage_.value();
    }
    T&& value() && requires (__is_constructible(E,const E&)) {
        if(!has_value())throw bad_expected_access<E>(static_cast<E&&>(storage_.error()));
        return static_cast<T&&>(storage_.value());
    }
    const T&& value() const && requires (__is_constructible(E,const E&) && __is_constructible(E,const E&&)) {
        if(!has_value())throw bad_expected_access<E>(static_cast<const E&&>(storage_.error()));
        return static_cast<const T&&>(storage_.value());
    }
    T& operator*() & noexcept { return storage_.value(); }
    const T& operator*() const & noexcept { return storage_.value(); }
    T&& operator*() && noexcept { return static_cast<T&&>(storage_.value()); }
    const T&& operator*() const && noexcept { return static_cast<const T&&>(storage_.value()); }
    T* operator->() noexcept { return __builtin_addressof(storage_.value()); }
    const T* operator->() const noexcept { return __builtin_addressof(storage_.value()); }
    E& error() & noexcept { return storage_.error(); }
    const E& error() const & noexcept { return storage_.error(); }
    E&& error() && noexcept { return static_cast<E&&>(storage_.error()); }
    const E&& error() const && noexcept { return static_cast<const E&&>(storage_.error()); }
    template<class F> auto transform_error(F&& fn) & requires (__is_constructible(T,T&)) {
        return map_error(*this,static_cast<F&&>(fn));
    }
    template<class F> auto transform_error(F&& fn) const & requires (__is_constructible(T,const T&)) {
        return map_error(*this,static_cast<F&&>(fn));
    }
    template<class F> auto transform_error(F&& fn) && requires (__is_constructible(T,T&&)) {
        return map_error(static_cast<expected&&>(*this),static_cast<F&&>(fn));
    }
    template<class F> auto transform_error(F&& fn) const && requires (__is_constructible(T,const T&&)) {
        return map_error(static_cast<const expected&&>(*this),static_cast<F&&>(fn));
    }
};

template<class E> requires cx::rt::native_expected_detail::needs_owner<E>
class expected<void,E> {
    cx::rt::native_expected_detail::owner<cx::rt::native_expected_detail::empty_success,E> storage_;
public:
    using value_type=void;
    using error_type=E;
    using unexpected_type=unexpected<E>;
    expected() noexcept : storage_() {}
    template<class G> requires (__is_constructible(E,const G&))
    explicit(!__is_convertible(const G&,E)) expected(const unexpected<G>& x)
        noexcept(__is_nothrow_constructible(E,const G&)) : storage_(x) {}
    template<class G> requires (__is_constructible(E,G&&))
    explicit(!__is_convertible(G&&,E)) expected(unexpected<G>&& x)
        noexcept(__is_nothrow_constructible(E,G&&)) : storage_(static_cast<unexpected<G>&&>(x)) {}
    bool has_value() const noexcept { return storage_.has_value(); }
    explicit operator bool() const noexcept { return has_value(); }
    void value() const & requires (__is_constructible(E,const E&)) {
        if(!has_value())throw bad_expected_access<E>(storage_.error());
    }
    void value() && requires (__is_constructible(E,const E&)) {
        if(!has_value())throw bad_expected_access<E>(static_cast<E&&>(storage_.error()));
    }
    void operator*() const noexcept { if (!has_value()) __builtin_trap(); }
    E& error() & noexcept { return storage_.error(); }
    const E& error() const & noexcept { return storage_.error(); }
    E&& error() && noexcept { return static_cast<E&&>(storage_.error()); }
    const E&& error() const && noexcept { return static_cast<const E&&>(storage_.error()); }
};
}
