// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/copyable_function.hpp is the freestanding owning callback"
#endif
#include "function.hpp"
#include <initializer_list>

namespace std { template<class Signature> class copyable_function; }

namespace cx::detail::copyable_function {
template<class> inline constexpr bool is_wrapper = false;
template<class S> inline constexpr bool is_wrapper<std::copyable_function<S>> = true;
template<class> inline constexpr bool is_tag = false;
template<class T> inline constexpr bool is_tag<std::in_place_type_t<T>> = true;

template<class R, class D, bool Const, bool Noexcept, class... A>
inline constexpr bool callable = [] {
    using F = std::conditional_t<Const, const D&, D&>;
    if constexpr (!std::is_copy_constructible_v<D> || !std::is_invocable_r_v<R, F, A...>) return false;
    else if constexpr (Noexcept && !std::is_nothrow_invocable_r_v<R, F, A...>) return false;
    else if constexpr (std::is_reference_v<R> && !std::is_reference_v<std::invoke_result_t<F, A...>>) return false;
    else if constexpr (Const) return true;
    else {
        using Other = D&&;
        if constexpr (!std::is_invocable_r_v<R, Other, A...>) return false;
        else if constexpr (Noexcept && !std::is_nothrow_invocable_r_v<R, Other, A...>) return false;
        else return !std::is_reference_v<R> || std::is_reference_v<std::invoke_result_t<Other, A...>>;
    }
}();

template<class R, bool Const, bool Noexcept, class... A>
class owner {
    struct operations {
        R (*invoke)(void*, A&&...) noexcept(Noexcept);
        void* (*clone)(const void*);
        void (*destroy)(void*) noexcept;
    };
    void* object_ = nullptr;
    const operations* operations_ = nullptr;

    template<class D> static R call(void* object, A&&... a) noexcept(Noexcept) {
        using F = std::conditional_t<Const, const D&, D&>;
        if constexpr (std::is_void_v<R>) { std::__invoke(static_cast<F>(*static_cast<D*>(object)), std::forward<A>(a)...); return; }
        else return std::__invoke(static_cast<F>(*static_cast<D*>(object)), std::forward<A>(a)...);
    }
    template<class D> static void* clone(const void* object) { return new D(*static_cast<const D*>(object)); }
    template<class D> static void destroy(void* object) noexcept { delete static_cast<D*>(object); }
    template<class D> static const operations* table() noexcept {
        static const operations value{&call<D>, &clone<D>, &destroy<D>};
        return &value;
    }
    void take(owner& other) noexcept {
        object_ = other.object_; operations_ = other.operations_;
        other.object_ = nullptr; other.operations_ = nullptr;
    }
protected:
    owner() noexcept = default;
    owner(const owner& other) {
        if (other.operations_) { object_ = other.operations_->clone(other.object_); operations_ = other.operations_; }
    }
    owner(owner&& other) noexcept { take(other); }
    owner& operator=(const owner& other) {
        if (this != std::addressof(other)) { owner temp(other); swap_owner(temp); }
        return *this;
    }
    owner& operator=(owner&& other) noexcept {
        if (this != std::addressof(other)) { clear(); take(other); }
        return *this;
    }
    template<class F, class D = std::decay_t<F>>
        requires(!is_tag<D> && !is_wrapper<D> && std::is_constructible_v<D, F> && callable<R, D, Const, Noexcept, A...>)
    owner(F&& value) {
        if constexpr (std::is_pointer_v<D> || std::is_member_pointer_v<D>) { const D probe = value; if (probe == nullptr) return; }
        object_ = new D(std::forward<F>(value)); operations_ = table<D>();
    }
    template<class D, class... P>
        requires(std::is_same_v<D, std::decay_t<D>> && std::is_constructible_v<D, P...> && callable<R, D, Const, Noexcept, A...>)
    explicit owner(std::in_place_type_t<D>, P&&... p) {
        object_ = new D(std::forward<P>(p)...); operations_ = table<D>();
    }
    ~owner() { clear(); }
    void clear() noexcept {
        auto* object = object_; auto* table = operations_;
        object_ = nullptr; operations_ = nullptr;
        if (table) table->destroy(object);
    }
    void swap_owner(owner& other) noexcept {
        auto* object = object_; object_ = other.object_; other.object_ = object;
        auto* table = operations_; operations_ = other.operations_; other.operations_ = table;
    }
    bool has_target() const noexcept { return operations_ != nullptr; }
    R invoke(A&&... a) const noexcept(Noexcept) {
        if (!operations_) __builtin_trap();
        if constexpr (std::is_void_v<R>) { operations_->invoke(object_, std::forward<A>(a)...); return; }
        else return operations_->invoke(object_, std::forward<A>(a)...);
    }
};
}

namespace std {
#define CX_COPYABLE_FUNCTION(QUALIFIERS, CONSTNESS, NOEXCEPTNESS) \
template<class R, class... A> class copyable_function<R(A...) QUALIFIERS noexcept(NOEXCEPTNESS)> \
    : private cx::detail::copyable_function::owner<R, CONSTNESS, NOEXCEPTNESS, A...> { \
    using base = cx::detail::copyable_function::owner<R, CONSTNESS, NOEXCEPTNESS, A...>; \
public: \
    using result_type = R; \
    copyable_function() noexcept = default; \
    copyable_function(nullptr_t) noexcept : base() {} \
    copyable_function(const copyable_function&) = default; \
    copyable_function(copyable_function&&) noexcept = default; \
    copyable_function& operator=(const copyable_function&) = default; \
    copyable_function& operator=(copyable_function&&) noexcept = default; \
    template<class F, class D = decay_t<F>> requires(!is_same_v<D, copyable_function> && \
        cx::detail::copyable_function::callable<R, D, CONSTNESS, NOEXCEPTNESS, A...>) \
    copyable_function(F&& value) : base(std::forward<F>(value)) {} \
    template<class D, class... P> requires(is_same_v<D, decay_t<D>> && \
        cx::detail::copyable_function::callable<R, D, CONSTNESS, NOEXCEPTNESS, A...>) \
    explicit copyable_function(in_place_type_t<D> tag, P&&... p) : base(tag, std::forward<P>(p)...) {} \
    copyable_function& operator=(nullptr_t) noexcept { this->clear(); return *this; } \
    void reset() noexcept { this->clear(); } \
    template<class F> requires(!is_same_v<decay_t<F>, copyable_function> && is_constructible_v<copyable_function, F>) \
    copyable_function& operator=(F&& value) { copyable_function temp(std::forward<F>(value)); swap(temp); return *this; } \
    explicit operator bool() const noexcept { return this->has_target(); } \
    R operator()(A... a) QUALIFIERS noexcept(NOEXCEPTNESS) { \
        if constexpr (is_void_v<R>) { this->invoke(std::forward<A>(a)...); return; } \
        else return this->invoke(std::forward<A>(a)...); \
    } \
    void swap(copyable_function& other) noexcept { this->swap_owner(other); } \
    friend bool operator==(const copyable_function& value, nullptr_t) noexcept { return !value; } \
};
CX_COPYABLE_FUNCTION(, false, false)
CX_COPYABLE_FUNCTION(, false, true)
CX_COPYABLE_FUNCTION(const, true, false)
CX_COPYABLE_FUNCTION(const, true, true)
#undef CX_COPYABLE_FUNCTION

template<class Signature>
void swap(copyable_function<Signature>& a, copyable_function<Signature>& b) noexcept { a.swap(b); }
template<class R, class... A> copyable_function(R(*)(A...)) -> copyable_function<R(A...)>;
template<class R, class... A> copyable_function(R(*)(A...) noexcept) -> copyable_function<R(A...) noexcept>;
template<class F> copyable_function(F) -> copyable_function<typename cx::detail::function::signature<decltype(&F::operator())>::type>;
}

#undef __cpp_lib_copyable_function
#define __cpp_lib_copyable_function 202306L
