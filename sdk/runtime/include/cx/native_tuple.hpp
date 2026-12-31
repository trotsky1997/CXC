// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native tuple requires -ffreestanding"
#endif
#include <utility>
#include <type_traits>

namespace cx::rt {
template<class T> class reference_wrapper;
namespace selected_tuple_detail {
template<class T> struct array_type:false_type{};
template<class T,std::size_t N> struct array_type<T[N]>:true_type{};
template<class T> struct array_type<T[]>:true_type{};
template<class T> struct function_type:false_type{};
template<class R,class... A> struct function_type<R(A...)>:true_type{};
template<class R,class... A> struct function_type<R(A...) noexcept>:true_type{};
template<class T> struct wrapper_type:false_type{};
template<class T> struct wrapper_type<reference_wrapper<T>>:true_type{};
template<std::size_t I,class... T> struct nth;
template<class T,class... R> struct nth<0,T,R...>{using type=T;};
template<std::size_t I,class T,class... R> struct nth<I,T,R...>{using type=typename nth<I-1,R...>::type;};
}
}
namespace std {
template<class... T> class tuple;
template<> class tuple<> {
public:
    constexpr tuple() noexcept=default;
};
template<class T,class... R> class tuple<T,R...> {
    static_assert(sizeof...(R)<16,"selected tuple has at most sixteen elements");
    static_assert(!cx::rt::is_rvalue_reference<T>::value &&
                  !cx::rt::selected_tuple_detail::array_type<cx::rt::remove_cvref_t<T>>::value &&
                  !cx::rt::selected_tuple_detail::function_type<cx::rt::remove_cvref_t<T>>::value &&
                  !cx::rt::is_same<T,void>::value,
                  "selected tuple owns objects or binds lvalue references, no arrays/functions/rvalue-reference slots");
    template<class...> friend class tuple;
    T head_;
    tuple<R...> tail_;
public:
    constexpr tuple() requires requires { T(); tuple<R...>(); } :head_(),tail_(){}
    template<class U,class... V>
    constexpr tuple(U&& value,V&&... rest)
        requires(sizeof...(V)==sizeof...(R)) &&
                requires { T(std::forward<U>(value));tuple<R...>(std::forward<V>(rest)...); }
        :head_(std::forward<U>(value)),tail_(std::forward<V>(rest)...){}
    constexpr tuple(const tuple&)=default;
    constexpr tuple(tuple&&)=default;
    constexpr tuple& operator=(const tuple& other){
        head_=other.head_;tail_=other.tail_;return *this;
    }
    constexpr tuple& operator=(tuple&& other)
        noexcept(__is_nothrow_assignable(T&,T&&) && __is_nothrow_assignable(tuple<R...>&,tuple<R...>&&)) {
        head_=std::forward<T>(other.head_);tail_=std::move(other.tail_);return *this;
    }
    template<class U,class... V> constexpr tuple& operator=(const tuple<U,V...>& other)
        requires(sizeof...(V)==sizeof...(R)) {
        head_=other.head_;tail_=other.tail_;return *this;
    }
    template<class U,class... V> constexpr tuple& operator=(tuple<U,V...>&& other)
        requires(sizeof...(V)==sizeof...(R)) {
        head_=std::forward<U>(other.head_);tail_=std::move(other.tail_);return *this;
    }
    template<class A,class B> constexpr tuple& operator=(const pair<A,B>& other)
        requires(sizeof...(R)==1) {
        head_=other.first;tail_.template access<0>()=other.second;return *this;
    }
    template<class A,class B> constexpr tuple& operator=(pair<A,B>&& other)
        requires(sizeof...(R)==1) {
        head_=std::forward<A>(other.first);tail_.template access<0>()=std::forward<B>(other.second);return *this;
    }
    // Actual element expression; reference slots remain lvalues even
    // in a const/rvalue tuple, owned values preserve cv/value category.
    template<size_t I> constexpr decltype(auto) access() & noexcept {
        static_assert(I<1+sizeof...(R),"tuple index outside extent");
        if constexpr(I==0)return (head_);
        else return tail_.template access<I-1>();
    }
    template<size_t I> constexpr decltype(auto) access() const & noexcept {
        static_assert(I<1+sizeof...(R),"tuple index outside extent");
        if constexpr(I==0)return (head_);
        else return tail_.template access<I-1>();
    }
    template<size_t I> constexpr decltype(auto) access() && noexcept {
        static_assert(I<1+sizeof...(R),"tuple index outside extent");
        if constexpr(I==0)return static_cast<T&&>(head_);
        else return std::move(tail_).template access<I-1>();
    }
    template<size_t I> constexpr decltype(auto) access() const && noexcept {
        static_assert(I<1+sizeof...(R),"tuple index outside extent");
        if constexpr(I==0)return static_cast<const T&&>(head_);
        else return std::move(tail_).template access<I-1>();
    }
};

template<class... U> tuple(U...)->tuple<U...>;

template<class T> struct tuple_size;
template<class... T> struct tuple_size<tuple<T...>>:integral_constant<size_t,sizeof...(T)>{};
template<class A,class B> struct tuple_size<pair<A,B>>:integral_constant<size_t,2>{};
// Leave the primary incomplete for records without a tuple protocol.
// Inheriting unconditionally from tuple_size<T> breaks substitution
// and ordinary member decomposition of const records.
namespace selected_tuple_detail {
template<class T> concept sized=requires { tuple_size<T>::value; };
}
template<class T> requires selected_tuple_detail::sized<T> struct tuple_size<const T>:tuple_size<T>{};
template<class T> requires selected_tuple_detail::sized<T> struct tuple_size<volatile T>:tuple_size<T>{};
template<class T> requires selected_tuple_detail::sized<T> struct tuple_size<const volatile T>:tuple_size<T>{};
template<class T> inline constexpr size_t tuple_size_v=tuple_size<T>::value;
template<size_t I,class T> struct tuple_element;
template<size_t I,class... T> struct tuple_element<I,tuple<T...>>{
    static_assert(I<sizeof...(T),"tuple index outside extent");
    using type=typename cx::rt::selected_tuple_detail::nth<I,T...>::type;
};
template<size_t I,class A,class B> struct tuple_element<I,pair<A,B>>{
    static_assert(I<2,"pair index outside extent");
    using type=typename cx::rt::selected_tuple_detail::nth<I,A,B>::type;
};
template<size_t I,class T> struct tuple_element<I,const T>{using type=const typename tuple_element<I,T>::type;};
template<size_t I,class T> struct tuple_element<I,volatile T>{using type=volatile typename tuple_element<I,T>::type;};
template<size_t I,class T> struct tuple_element<I,const volatile T>{using type=const volatile typename tuple_element<I,T>::type;};
template<size_t I,class T> using tuple_element_t=typename tuple_element<I,T>::type;

template<size_t I,class... T> constexpr decltype(auto) get(tuple<T...>& t) noexcept{return t.template access<I>();}
template<size_t I,class... T> constexpr decltype(auto) get(const tuple<T...>& t) noexcept{return t.template access<I>();}
template<size_t I,class... T> constexpr decltype(auto) get(tuple<T...>&& t) noexcept{return std::move(t).template access<I>();}
template<size_t I,class... T> constexpr decltype(auto) get(const tuple<T...>&& t) noexcept{return std::move(t).template access<I>();}
} // namespace std
// The selected pair is defined in cx::rt. Tuple-like decomposition
// looks up get by ADL only; qualified std::get names the same functions.
namespace cx::rt {
template<std::size_t I,class A,class B> constexpr decltype(auto) get(pair<A,B>& p) noexcept{
    static_assert(I<2,"pair index outside extent");if constexpr(I==0)return(p.first);else return(p.second);
}
template<std::size_t I,class A,class B> constexpr decltype(auto) get(const pair<A,B>& p) noexcept{
    static_assert(I<2,"pair index outside extent");if constexpr(I==0)return(p.first);else return(p.second);
}
template<std::size_t I,class A,class B> constexpr decltype(auto) get(pair<A,B>&& p) noexcept{
    static_assert(I<2,"pair index outside extent");if constexpr(I==0)return static_cast<A&&>(p.first);else return static_cast<B&&>(p.second);
}
template<std::size_t I,class A,class B> constexpr decltype(auto) get(const pair<A,B>&& p) noexcept{
    static_assert(I<2,"pair index outside extent");if constexpr(I==0)return static_cast<const A&&>(p.first);else return static_cast<const B&&>(p.second);
}
} // namespace cx::rt
namespace std {
using cx::rt::get;
template<class... T> constexpr auto make_tuple(T&&... value){
    static_assert((!cx::rt::selected_tuple_detail::array_type<cx::rt::remove_cvref_t<T>>::value&&...),
                  "selected make_tuple rejects implicit array decay");
    static_assert((!cx::rt::selected_tuple_detail::function_type<cx::rt::remove_cvref_t<T>>::value&&...),
                  "selected make_tuple rejects implicit function decay");
    static_assert((!cx::rt::selected_tuple_detail::wrapper_type<cx::rt::remove_cvref_t<T>>::value&&...),
                  "selected make_tuple rejects implicit reference-wrapper unwrapping; use tie");
    return tuple<cx::rt::remove_cvref_t<T>...>(std::forward<T>(value)...);
}
template<class... T> constexpr tuple<T&...> tie(T&... value) noexcept{return tuple<T&...>(value...);}
// Apply the selected tuple or pair to a direct callable. Keep the same
// argument categories as get and preserve both references and void.
namespace selected_tuple_detail {
template<class F,class Tuple,size_t... I>
constexpr decltype(auto) apply_impl(F&& fn,Tuple&& values,index_sequence<I...>)
    noexcept(noexcept(std::forward<F>(fn)(std::get<I>(std::forward<Tuple>(values))...))) {
    return std::forward<F>(fn)(std::get<I>(std::forward<Tuple>(values))...);
}
}
template<class F,class Tuple>
constexpr decltype(auto) apply(F&& fn,Tuple&& values)
    noexcept(noexcept(selected_tuple_detail::apply_impl(std::forward<F>(fn),std::forward<Tuple>(values),
        make_index_sequence<tuple_size_v<remove_cvref_t<Tuple>>>{}))) {
    return selected_tuple_detail::apply_impl(std::forward<F>(fn),std::forward<Tuple>(values),
        make_index_sequence<tuple_size_v<remove_cvref_t<Tuple>>>{});
}
namespace selected_tuple_detail {
template<size_t I,size_t N,class A,class B> constexpr bool equal(const A& a,const B& b){
    if constexpr(I==N)return true;
    else return std::get<I>(a)==std::get<I>(b)&&equal<I+1,N>(a,b);
}
template<size_t I,size_t N,class A,class B> constexpr bool less(const A& a,const B& b){
    if constexpr(I==N)return false;
    else {
        if(std::get<I>(a)<std::get<I>(b))return true;
        if(std::get<I>(b)<std::get<I>(a))return false;
        return less<I+1,N>(a,b);
    }
}
}
template<class... A,class... B> constexpr bool operator==(const tuple<A...>& a,const tuple<B...>& b)
    requires(sizeof...(A)==sizeof...(B)){return selected_tuple_detail::equal<0,sizeof...(A)>(a,b);}
template<class... A,class... B> constexpr bool operator<(const tuple<A...>& a,const tuple<B...>& b)
    requires(sizeof...(A)==sizeof...(B)){return selected_tuple_detail::less<0,sizeof...(A)>(a,b);}
template<class... A,class... B> constexpr bool operator>(const tuple<A...>& a,const tuple<B...>& b)
    requires(sizeof...(A)==sizeof...(B)){return selected_tuple_detail::less<0,sizeof...(A)>(b,a);}
} // namespace std
