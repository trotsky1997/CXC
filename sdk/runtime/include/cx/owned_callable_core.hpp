// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/functional_core.hpp>

namespace cx::rt {

// One concrete owned callable, bounded inline payload, no allocation or
// type erasure. The callable itself is owned; resources it only borrows
// remain the caller's responsibility. Only actual bool-returning
// invocations are admitted by this parser-callback prerequisite.
template<class F> class owned_callable {
    static_assert(!is_reference<F>::value, "owned callable requires an owning value type");
    static_assert(sizeof(F) <= 64, "owned callable payload exceeds 64 bytes");
    static_assert(alignof(F) <= 16, "owned callable alignment exceeds 16 bytes");
    F callable_;
    bool active_;
public:
    explicit owned_callable(F&& callable)
        : callable_(cx::rt::move(callable)), active_(true) {}
    owned_callable(const owned_callable&) = delete;
    owned_callable& operator=(const owned_callable&) = delete;
    owned_callable& operator=(owned_callable&&) = delete;

    // F must have valid ordinary move/destruction semantics, including
    // a valid moved-from state. The source owner becomes uncallable.
    owned_callable(owned_callable&& other)
        : callable_(cx::rt::move(other.callable_)), active_(other.active_) {
        other.active_ = false;
    }

    bool active() const noexcept { return active_; }
    static constexpr unsigned maximum_callable_bytes() noexcept { return 64; }
    static constexpr unsigned maximum_callable_alignment() noexcept { return 16; }

    template<class... Args>
    bool try_invoke(bool& result, Args&&... args) {
        static_assert(is_same<decltype(cx::rt::invoke(cx::rt::declval<F&>(),
                           cx::rt::declval<Args&&>()...)),bool>::value,
                      "owned callable must return bool");
        if (!active_) return false;
        const bool value = cx::rt::invoke(callable_, cx::rt::forward<Args>(args)...);
        result = value;
        return true;
    }
};

} // namespace cx::rt
