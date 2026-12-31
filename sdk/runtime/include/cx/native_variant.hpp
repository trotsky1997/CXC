// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native variant requires -ffreestanding"
#endif
#include <cx/native_placement_new.hpp>
#include <utility>
#include <cstddef>

namespace std {
template<class... T> class variant;
inline constexpr size_t variant_npos=static_cast<size_t>(-1);
struct monostate {
    friend constexpr bool operator==(monostate,monostate) noexcept { return true; }
};
class bad_variant_access : public exception {
public:
    const char* what() const noexcept override { return "bad variant access"; }
};
}

namespace cx::rt::native_variant_detail {
using std::size_t;
template<class T> struct type_tag : false_type {};
template<class U> struct type_tag<std::in_place_type_t<U>> : true_type {};
template<size_t I,class... T> struct nth;
template<class H,class... T> struct nth<0,H,T...> {using type=H;};
template<size_t I,class H,class... T> struct nth<I,H,T...> : nth<I-1,T...> {};
template<class U,class... T>
inline constexpr size_t count=(size_t(is_same<U,T>::value)+...+0);
template<class U,class H,class... T> constexpr size_t position() noexcept {
    if constexpr (is_same<U,H>::value) return 0;
    else return 1+position<U,T...>();
}
template<class T> inline constexpr bool supported=
    __is_object(T) && !__is_array(T) && is_same<T,remove_cv_t<T>>::value &&
    alignof(T)<=16 && __is_nothrow_constructible(T,T&&) && __is_nothrow_destructible(T);

// Typed recursive union. Every tail on the path to the active member is
// itself a live union. Destruction belongs to the outer tagged owner.
template<class... T> union slot;
template<> union slot<> { unsigned char empty; };
template<class H,class... T> union slot<H,T...> {
    unsigned char empty;
    H head;
    slot<T...> tail;
    static constexpr bool trivial=__is_trivially_copyable(H) && (__is_trivially_copyable(T)&&...);
    slot() noexcept : empty(0) {}
    slot(const slot&)=default;
    slot(slot&&)=default;
    slot& operator=(const slot&)=default;
    slot& operator=(slot&&)=default;
    ~slot() requires (trivial) =default;
    ~slot() requires (!trivial) {}

    template<class U,class... Args> void build(Args&&... args) {
        if constexpr (is_same<H,U>::value)
            ::new (static_cast<void*>(__builtin_addressof(head))) H(static_cast<Args&&>(args)...);
        else {
            ::new (static_cast<void*>(__builtin_addressof(tail))) slot<T...>();
            tail.template build<U>(static_cast<Args&&>(args)...);
        }
    }
    template<class U> U* address() noexcept {
        if constexpr (is_same<H,U>::value) return __builtin_addressof(head);
        else return tail.template address<U>();
    }
    template<class U> const U* address() const noexcept {
        if constexpr (is_same<H,U>::value) return __builtin_addressof(head);
        else return tail.template address<U>();
    }
    bool equal(size_t index,const slot& other) const {
        if (!index) return static_cast<bool>(head==other.head);
        if constexpr (sizeof...(T)) return tail.equal(index-1,other.tail);
        return false;
    }
    void release(size_t index) noexcept {
        if (!index) head.~H();
        else if constexpr (sizeof...(T)) {
            tail.release(index-1);
            using Tail=slot<T...>;
            tail.~Tail();
        }
    }
    template<bool Assign,class Source>
    void transfer(size_t index,Source&& source) {
        if (!index) {
            if constexpr (Assign) head=static_cast<Source&&>(source).head;
            else ::new (static_cast<void*>(__builtin_addressof(head))) H(static_cast<Source&&>(source).head);
        } else if constexpr (sizeof...(T)) {
            if constexpr (!Assign)
                ::new (static_cast<void*>(__builtin_addressof(tail))) slot<T...>();
            tail.template transfer<Assign>(index-1,static_cast<Source&&>(source).tail);
        }
    }
};

template<class T> concept equality_testable = requires(const T& a,const T& b) { static_cast<bool>(a==b); };

template<bool Trivial,class... T> struct owner {
    slot<T...> data;
    size_t active=std::variant_npos;
};
template<class... T> struct owner<false,T...> {
    slot<T...> data;
    size_t active=std::variant_npos;
    owner() noexcept=default;
    ~owner() noexcept { if (active!=std::variant_npos) data.release(active); }
    owner(const owner& source) requires ((__is_constructible(T,const T&))&&...) {
        data.template transfer<false>(source.active,source.data);
        active=source.active;
    }
    owner(owner&& source) noexcept {
        data.template transfer<false>(source.active,cx::rt::move(source.data));
        active=source.active;
    }
    owner& operator=(const owner& source)
        requires ((__is_constructible(T,const T&)&&__is_assignable(T&,const T&))&&...) {
        if (this==&source) return *this;
        if (active==source.active) data.template transfer<true>(active,source.data);
        else {
            // Preserve the destination until the potentially throwing copy
            // completes. Each supported alternative transfers without throwing.
            owner staged(source);
            data.release(active);
            data.template transfer<false>(source.active,cx::rt::move(staged.data));
            active=source.active;
        }
        return *this;
    }
    owner& operator=(owner&& source) noexcept((__is_nothrow_assignable(T&,T&&)&&...))
        requires ((__is_assignable(T&,T&&))&&...) {
        if (this==&source) return *this;
        if (active==source.active) data.template transfer<true>(active,cx::rt::move(source.data));
        else {
            data.release(active);
            data.template transfer<false>(source.active,cx::rt::move(source.data));
            active=source.active;
        }
        return *this;
    }
};
}

namespace std {
template<class V> struct variant_size;
template<class... T> struct variant_size<variant<T...>> : cx::rt::integral_constant<size_t,sizeof...(T)> {};
template<class V> struct variant_size<const V> : variant_size<V> {};
template<class V> inline constexpr size_t variant_size_v=variant_size<V>::value;
template<size_t I,class V> struct variant_alternative;
template<size_t I,class... T> struct variant_alternative<I,variant<T...>>
    : cx::rt::native_variant_detail::nth<I,T...> {};
template<size_t I,class V> struct variant_alternative<I,const V> {
    using type=const typename variant_alternative<I,V>::type;
};
template<size_t I,class V> using variant_alternative_t=typename variant_alternative<I,V>::type;

// Exact, distinct alternative types only. Every operation preserves an
// active value, including failed copies and failed same-type assignments.
template<class... T> class variant {
    static_assert(sizeof...(T)>0 && (cx::rt::native_variant_detail::supported<T>&&...),
                  "selected variant requires movable, unqualified objects with nonthrowing transfer and destruction");
    static_assert(((cx::rt::native_variant_detail::count<T,T...> == 1)&&...),
                  "selected variant requires distinct alternatives");
    using First=typename cx::rt::native_variant_detail::nth<0,T...>::type;
    cx::rt::native_variant_detail::owner<(__is_trivially_copyable(T)&&...),T...> state_;
public:
    variant() noexcept(__is_nothrow_constructible(First)) requires (__is_constructible(First)) {
        ::new (static_cast<void*>(__builtin_addressof(state_.data.head))) First();
        state_.active=0;
    }
    // Construct directly in the selected union member. The owner stays
    // disengaged during a throwing constructor and releases no dead member.
    template<class U,class... Args>
        requires (cx::rt::native_variant_detail::count<U,T...> == 1 && __is_constructible(U,Args&&...))
    explicit variant(in_place_type_t<U>,Args&&... args)
        noexcept(__is_nothrow_constructible(U,Args&&...)) {
        state_.data.template build<U>(static_cast<Args&&>(args)...);
        state_.active=cx::rt::native_variant_detail::position<U,T...>();
    }
    template<class U> requires (cx::rt::native_variant_detail::count<cx::rt::remove_cvref_t<U>,T...> == 1 &&
                                !cx::rt::native_variant_detail::type_tag<cx::rt::remove_cvref_t<U>>::value &&
                                __is_constructible(cx::rt::remove_cvref_t<U>,U&&))
    variant(U&& x) noexcept(__is_nothrow_constructible(cx::rt::remove_cvref_t<U>,U&&)) {
        state_.data.template build<cx::rt::remove_cvref_t<U>>(static_cast<U&&>(x));
        state_.active=cx::rt::native_variant_detail::position<cx::rt::remove_cvref_t<U>,T...>();
    }
    size_t index() const noexcept { return state_.active; }
    bool valueless_by_exception() const noexcept { return state_.active==variant_npos; }
    friend bool operator==(const variant& left,const variant& right)
        requires ((cx::rt::native_variant_detail::equality_testable<T>)&&...) {
        if (left.index()!=right.index()) return false;
        return left.valueless_by_exception() || left.state_.data.equal(left.index(),right.state_.data);
    }
    template<class U> U* selected() noexcept {
        static_assert(cx::rt::native_variant_detail::count<U,T...> == 1);
        if (index()!=cx::rt::native_variant_detail::position<U,T...>()) return nullptr;
        return state_.data.template address<U>();
    }
    template<class U> const U* selected() const noexcept {
        static_assert(cx::rt::native_variant_detail::count<U,T...> == 1);
        if (index()!=cx::rt::native_variant_detail::position<U,T...>()) return nullptr;
        return state_.data.template address<U>();
    }
};
template<class U,class... T> U* get_if(variant<T...>* v) noexcept {
    return v ? v->template selected<U>() : nullptr;
}
template<class U,class... T> const U* get_if(const variant<T...>* v) noexcept {
    return v ? v->template selected<U>() : nullptr;
}
template<class U,class... T> bool holds_alternative(const variant<T...>& v) noexcept {
    return v.template selected<U>()!=nullptr;
}
template<class U,class... T> U& get(variant<T...>& v) {
    if (auto* p=v.template selected<U>()) return *p;
    throw bad_variant_access{};
}
template<class U,class... T> const U& get(const variant<T...>& v) {
    if (auto* p=v.template selected<U>()) return *p;
    throw bad_variant_access{};
}
template<class U,class... T> U&& get(variant<T...>&& v) {
    return static_cast<U&&>(std::get<U>(v));
}
template<class U,class... T> const U&& get(const variant<T...>&& v) {
    return static_cast<const U&&>(std::get<U>(v));
}
}

namespace cx::rt::native_variant_detail {
template<size_t I,class R,class F,class V>
R dispatch(F&& visitor,V&& v) {
    using X=remove_cvref_t<V>;
    using U=std::variant_alternative_t<I,X>;
    static_assert(is_same<R,decltype(static_cast<F&&>(visitor)(std::get<U>(static_cast<V&&>(v))))>::value,
                  "selected visit requires one result type");
    if (v.index()==I) return static_cast<F&&>(visitor)(std::get<U>(static_cast<V&&>(v)));
    if constexpr (I+1<std::variant_size_v<X>)
        return dispatch<I+1,R>(static_cast<F&&>(visitor),static_cast<V&&>(v));
    else throw std::bad_variant_access{};
}
}
namespace std {
template<class F,class V> decltype(auto) visit(F&& visitor,V&& v) {
    using U=variant_alternative_t<0,cx::rt::remove_cvref_t<V>>;
    using R=decltype(static_cast<F&&>(visitor)(std::get<U>(static_cast<V&&>(v))));
    return cx::rt::native_variant_detail::dispatch<0,R>(static_cast<F&&>(visitor),static_cast<V&&>(v));
}
}
