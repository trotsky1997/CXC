// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/functional_core.hpp>
#include <cx/floating_hash_core.hpp>
#include <cx/text_hash_core.hpp>
#include <cx/copyable_enum_callback.hpp>
#include <cx/native_exception_base.hpp>
#include <string>

// Selected finite Native parser-functional component; deliberately not
// a universal ISO functional library. No include_next, host frontend or
// arbitrary callback allocation. Unsupported signatures are incomplete,
// and unsupported target forms/capacity are compile-time errors.
namespace std {

template<class T=void> struct less : cx::rt::less<T> {
    static_assert(!cx::rt::is_pointer<T>::value,"selected less does not provide pointer total ordering");
};
template<> struct less<void> {
    using is_transparent=void;
    template<class L,class R>
    constexpr auto operator()(L&& left,R&& right) const
        -> decltype(cx::rt::less<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right))) {
        using A=cx::rt::remove_cvref_t<L>;
        using B=cx::rt::remove_cvref_t<R>;
        // Heterogeneous map lookup compares a live C string with a
        // counted key by value. Never order two addresses this way.
        if constexpr (cx::rt::is_same<A,string>::value &&
                      (cx::rt::is_same<B,char*>::value || cx::rt::is_same<B,const char*>::value))
            return left.compare(right)<0;
        else if constexpr (cx::rt::is_same<B,string>::value &&
                           (cx::rt::is_same<A,char*>::value || cx::rt::is_same<A,const char*>::value))
            return right.compare(left)>0;
        else {
            static_assert(!cx::rt::is_pointer<A>::value && !cx::rt::is_pointer<B>::value,
                          "selected less does not provide pointer total ordering");
            return cx::rt::less<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right));
        }
    }
};
template<class T=void> struct equal_to : cx::rt::equal_to<T> {
    static_assert(!cx::rt::is_pointer<T>::value,"selected equal_to requires nonpointer operands");
};
template<> struct equal_to<void> {
    using is_transparent=void;
    template<class L,class R>
    constexpr auto operator()(L&& left,R&& right) const
        -> decltype(cx::rt::equal_to<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right))) {
        static_assert(!cx::rt::is_pointer<cx::rt::remove_cvref_t<L>>::value &&
                      !cx::rt::is_pointer<cx::rt::remove_cvref_t<R>>::value,
                      "selected equal_to requires nonpointer operands");
        return cx::rt::equal_to<void>{}(cx::rt::forward<L>(left),cx::rt::forward<R>(right));
    }
};

// Class primary (not an alias) so actual user/library specializations are
// possible; only the actual vendor-required finite types are supplied.
template<class T> struct hash;
template<> struct hash<bool> : cx::rt::scalar_hash<bool> {};
template<> struct hash<int32_t> {
    constexpr size_t operator()(int32_t value)const noexcept {
        return cx::rt::scalar_hash<int64_t>{}(static_cast<int64_t>(value));
    }
};
template<> struct hash<uint32_t> {
    constexpr size_t operator()(uint32_t value)const noexcept {
        return cx::rt::scalar_hash<uint64_t>{}(static_cast<uint64_t>(value));
    }
};
template<> struct hash<int64_t> : cx::rt::scalar_hash<int64_t> {};
template<> struct hash<uint64_t> : cx::rt::scalar_hash<uint64_t> {};
template<> struct hash<uint8_t> : cx::rt::scalar_hash<uint8_t> {};
template<> struct hash<double> : cx::rt::scalar_hash<double> {};
template<> struct hash<string> {
    size_t operator()(const string& value) const noexcept {
        return cx::rt::char_text_hash(value.data(),value.size());
    }
};

// Exact actual parser callback signature. The inline owner's static
// constraints admit only genuinely const-callable finite nonthrowing
// copy/move/destroy targets; invocation can throw and is not swallowed.
template<class Signature> class function;
template<class Event,class Context> class function<bool(int,Event,Context&)> {
    using Owner=cx::rt::copyable_throwing_enum_callback<Event,Context>;
    Owner owner_;
public:
    function() noexcept=default;
    function(decltype(nullptr)) noexcept {}
    function(const function& other) noexcept : owner_(other.owner_) {}
    function(function&& other) noexcept : owner_(cx::rt::move(other.owner_)) {}
    function& operator=(const function&)=delete;
    function& operator=(function&&)=delete;
    ~function() noexcept=default;

    template<class F>
        requires(!cx::rt::is_same<cx::rt::remove_cvref_t<F>,function>::value &&
                 !cx::rt::is_same<cx::rt::remove_cvref_t<F>,decltype(nullptr)>::value)
    function(F&& target) noexcept {
        using T=cx::rt::remove_cvref_t<F>;
        static_assert(!cx::rt::is_pointer<T>::value,"selected function requires a finite callable object");
        if constexpr(cx::rt::is_lvalue_reference<F>::value) owner_.emplace_copy(target);
        else owner_.emplace(cx::rt::forward<F>(target));
    }

    explicit operator bool() const noexcept { return static_cast<bool>(owner_); }

    bool operator()(int depth,Event event,Context& context) const {
        bool observed=false;
        if(!owner_.try_invoke(observed,depth,event,context)) throw bad_function_call{};
        return observed;
    }
};

} // namespace std
