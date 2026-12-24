// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/function_ref.hpp is the freestanding non-owning callback; use <functional> when hosted"
#endif

#include <type_traits>
#include <utility>
#include <bits/invoke.h>

namespace std {
template<class Signature> class function_ref;
}

namespace cx::detail::function_ref {

template<class R, class F, bool Noexcept, class... A>
inline constexpr bool compatible = [] {
    if constexpr (!std::is_invocable_r_v<R, F, A...>)
        return false;
    else if constexpr (Noexcept && !std::is_nothrow_invocable_r_v<R, F, A...>)
        return false;
    else if constexpr (std::is_reference_v<R>) {
#if defined(__cpp_lib_reference_from_temporary) && __cpp_lib_reference_from_temporary >= 202202L
        return !std::reference_converts_from_temporary_v<R, std::invoke_result_t<F, A...>>;
#else
        // Without the temporary-reference trait, accept only direct reference
        // bindings with pointer-compatible referents.
        using result = std::invoke_result_t<F, A...>;
        return std::is_reference_v<result> &&
            std::is_convertible_v<std::add_pointer_t<std::remove_reference_t<result>>,
                                  std::add_pointer_t<std::remove_reference_t<R>>>;
#endif
    } else
        return true;
}();

// Function pointers are stored in a function-pointer slot. Converting between
// function-pointer types and back preserves the original pointer value.
union bound_entity {
    const volatile void* object;
    void (*function)();

    explicit bound_entity(const volatile void* p) noexcept : object(p) {}
    explicit bound_entity(void (*p)()) noexcept : function(p) {}
};

template<class Self, class R, bool Const, bool Noexcept, class... A>
class reference {
    using thunk = R (*)(bound_entity, A&&...) noexcept(Noexcept);
    bound_entity bound_;
    thunk invoke_;

    template<class F>
    static R call_object(bound_entity bound, A&&... a) noexcept(Noexcept) {
        using target = std::conditional_t<Const, std::add_const_t<F>, F>;
        auto* p = static_cast<target*>(const_cast<void*>(bound.object));
        if constexpr (std::is_void_v<R>) {
            std::__invoke(*p, std::forward<A>(a)...);
            return;
        } else {
            return std::__invoke(*p, std::forward<A>(a)...);
        }
    }

    template<class F>
    static R call_function(bound_entity bound, A&&... a) noexcept(Noexcept) {
        auto p = reinterpret_cast<F*>(bound.function);
        if constexpr (std::is_void_v<R>) {
            std::__invoke(p, std::forward<A>(a)...);
            return;
        } else {
            return std::__invoke(p, std::forward<A>(a)...);
        }
    }

public:
    template<class F>
        requires (std::is_function_v<F> && compatible<R, F*, Noexcept, A...>)
    reference(F* f) noexcept
        : bound_(reinterpret_cast<void (*)()>(f)), invoke_(&call_function<F>) {
        // A function pointer passed to function_ref must be non-null.
        if (!f) __builtin_trap();
    }

    template<class F>
        requires (std::is_object_v<F> &&
                  !std::is_same_v<std::remove_cv_t<F>, Self> &&
                  !std::is_same_v<std::remove_cv_t<F>, reference> &&
                  !std::is_pointer_v<F> && !std::is_member_pointer_v<F> &&
                  compatible<R, std::conditional_t<Const, std::add_const_t<F>, F>&,
                             Noexcept, A...>)
    reference(F& f) noexcept
        : bound_(__builtin_addressof(f)), invoke_(&call_object<F>) {}

    // Object targets must be lvalues. Function pointers are copied by value.
    template<class F>
        requires (!std::is_lvalue_reference_v<F> &&
                  !std::is_pointer_v<std::remove_cvref_t<F>> &&
                  !std::is_same_v<std::remove_cvref_t<F>, Self>)
    reference(F&&) = delete;

    reference(const reference&) noexcept = default;
    reference& operator=(const reference&) noexcept = default;

    R operator()(A... a) const noexcept(Noexcept) {
        if constexpr (std::is_void_v<R>) {
            invoke_(bound_, std::forward<A>(a)...);
            return;
        } else {
            return invoke_(bound_, std::forward<A>(a)...);
        }
    }
};

// This profile supports callable lvalues and function pointers. Compile-time
// callable binding through std::nontype is outside this profile.
} // namespace cx::detail::function_ref

namespace std {
#define CX_FUNCTION_REF(QUALIFIERS, CONSTNESS, EXCEPT)                          \
template<class R, class... A>                                                  \
class function_ref<R(A...) QUALIFIERS noexcept(EXCEPT)>                         \
    : public cx::detail::function_ref::reference<                               \
          function_ref<R(A...) QUALIFIERS noexcept(EXCEPT)>,                   \
          R, CONSTNESS, EXCEPT, A...> {                                        \
    using base = cx::detail::function_ref::reference<                          \
        function_ref<R(A...) QUALIFIERS noexcept(EXCEPT)>,                     \
        R, CONSTNESS, EXCEPT, A...>;                                          \
public:                                                                        \
    using base::base;                                                         \
    function_ref(const function_ref&) noexcept = default;                      \
    function_ref& operator=(const function_ref&) noexcept = default;          \
};

CX_FUNCTION_REF(, false, false)
CX_FUNCTION_REF(, false, true)
CX_FUNCTION_REF(const, true, false)
CX_FUNCTION_REF(const, true, true)
#undef CX_FUNCTION_REF
} // namespace std

#undef __cpp_lib_function_ref
#define __cpp_lib_function_ref 202306L
