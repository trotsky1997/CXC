// SPDX-License-Identifier: Apache-2.0
#pragma once

// Dependency-free elementary type transformations and predicates owned by
// the Native runtime. These are building blocks, not a complete <type_traits>.
namespace cx::rt {

template<class T, T V> struct integral_constant {
    static constexpr T value = V;
    using value_type = T;
    using type = integral_constant<T,V>;
    constexpr operator value_type() const noexcept { return value; }
    constexpr value_type operator()() const noexcept { return value; }
};
template<bool V> using bool_constant = integral_constant<bool,V>;
using true_type = bool_constant<true>;
using false_type = bool_constant<false>;

template<class T> struct type_identity { using type = T; };
template<class T> using type_identity_t = typename type_identity<T>::type;
template<class...> using void_t = void;

template<bool, class T = void> struct enable_if {};
template<class T> struct enable_if<true,T> { using type = T; };
template<bool B, class T = void> using enable_if_t = typename enable_if<B,T>::type;

template<bool, class T, class F> struct conditional { using type = T; };
template<class T, class F> struct conditional<false,T,F> { using type = F; };
template<bool B, class T, class F> using conditional_t = typename conditional<B,T,F>::type;

template<class T, class U> struct is_same : false_type {};
template<class T> struct is_same<T,T> : true_type {};

template<class T> struct remove_reference { using type = T; };
template<class T> struct remove_reference<T&> { using type = T; };
template<class T> struct remove_reference<T&&> { using type = T; };
template<class T> using remove_reference_t = typename remove_reference<T>::type;

template<class T> struct remove_const { using type = T; };
template<class T> struct remove_const<const T> { using type = T; };
template<class T> struct remove_volatile { using type = T; };
template<class T> struct remove_volatile<volatile T> { using type = T; };
template<class T> struct remove_cv {
    using type = typename remove_const<typename remove_volatile<T>::type>::type;
};
template<class T> using remove_cv_t = typename remove_cv<T>::type;
template<class T> struct remove_cvref { using type = remove_cv_t<remove_reference_t<T>>; };
template<class T> using remove_cvref_t = typename remove_cvref<T>::type;

template<class T> struct is_const : false_type {};
template<class T> struct is_const<const T> : true_type {};
template<class T> struct is_lvalue_reference : false_type {};
template<class T> struct is_lvalue_reference<T&> : true_type {};
template<class T> struct is_rvalue_reference : false_type {};
template<class T> struct is_rvalue_reference<T&&> : true_type {};
template<class T> struct is_reference
    : bool_constant<is_lvalue_reference<T>::value || is_rvalue_reference<T>::value> {};

namespace trait_detail {
template<class T> struct is_pointer_impl : false_type {};
template<class T> struct is_pointer_impl<T*> : true_type {};
template<class T> struct remove_pointer_impl { using type = T; };
template<class T> struct remove_pointer_impl<T*> { using type = T; };
}
template<class T> struct is_pointer : trait_detail::is_pointer_impl<remove_cv_t<T>> {};
// Preserve any cv-qualification of a non-pointer; remove only a top-level
// pointer's cv-qualification and indirection when it is a pointer.
template<class T> struct remove_pointer {
    using type = conditional_t<is_pointer<T>::value,
        typename trait_detail::remove_pointer_impl<remove_cv_t<T>>::type,T>;
};
template<class T> using remove_pointer_t = typename remove_pointer<T>::type;

// Delegate to the actual compiler's typed C++ copy/move/destructor
// eligibility analysis, not layout size, aggregate status or a guessed
// whitelist. Complete element type (or cv void) is the trait precondition.
template<class T> struct is_trivially_copyable : bool_constant<__is_trivially_copyable(T)> {};
template<class T> inline constexpr bool is_trivially_copyable_v = is_trivially_copyable<T>::value;

} // namespace cx::rt
