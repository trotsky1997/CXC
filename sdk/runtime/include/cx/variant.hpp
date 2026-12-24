// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/variant.hpp is the freestanding owning variant; use <variant> when hosted"
#endif
#ifndef _GLIBCXX_VARIANT
#define _GLIBCXX_VARIANT 1
#endif
#include <compare>
#include <cstddef>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>
#include <bits/invoke.h>
#include <bits/stl_construct.h>
#undef __cpp_lib_variant
#define __cpp_lib_variant 202106L
namespace std {
template<class... T> class variant;
inline constexpr size_t variant_npos=size_t(-1);
struct monostate {
    friend constexpr bool operator==(monostate,monostate)noexcept=default;
    friend constexpr strong_ordering operator<=>(monostate,monostate)noexcept=default;
};
template<class T> struct variant_size;
template<class... T> struct variant_size<variant<T...>>:integral_constant<size_t,sizeof...(T)>{};
template<class T> struct variant_size<const T>:variant_size<T>{};
template<class T> struct variant_size<volatile T>:variant_size<T>{};
template<class T> struct variant_size<const volatile T>:variant_size<T>{};
template<class T> inline constexpr size_t variant_size_v=variant_size<T>::value;
template<size_t I,class T> struct variant_alternative;
template<size_t I,class T> using variant_alternative_t=typename variant_alternative<I,T>::type;
}
namespace cx::detail::variant {
template<std::size_t I,class... T> struct nth;
template<class H,class... T> struct nth<0,H,T...>{using type=H;};
template<std::size_t I,class H,class... T> struct nth<I,H,T...>:nth<I-1,T...>{};
template<std::size_t I,class... T> using nth_t=typename nth<I,T...>::type;
template<class U,class... T> inline constexpr std::size_t count=(std::size_t(std::is_same_v<U,T>)+...+0);
template<class U,std::size_t I,class... T> struct find;
template<class U,std::size_t I> struct find<U,I>:std::integral_constant<std::size_t,std::variant_npos>{};
template<class U,std::size_t I,class H,class... T> struct find<U,I,H,T...>
    :std::conditional_t<std::is_same_v<U,H>,std::integral_constant<std::size_t,I>,find<U,I+1,T...>>{};
template<class> inline constexpr bool is_variant=false;
template<class... T> inline constexpr bool is_variant<std::variant<T...>> = true;

template<class... T>constexpr std::variant<T...>& as_variant(std::variant<T...>& value)noexcept{return value;}
template<class... T>constexpr const std::variant<T...>& as_variant(const std::variant<T...>& value)noexcept{return value;}
template<class... T>constexpr std::variant<T...>&& as_variant(std::variant<T...>&& value)noexcept{return std::move(value);}
template<class... T>constexpr const std::variant<T...>&& as_variant(const std::variant<T...>&& value)noexcept{return std::move(value);}
template<class V>concept usable_variant=requires(V&& value){as_variant(std::forward<V>(value));};

template<class> inline constexpr bool is_in_place=false;
template<std::size_t I> inline constexpr bool is_in_place<std::in_place_index_t<I>> = true;
template<class T> inline constexpr bool is_in_place<std::in_place_type_t<T>> = true;
template<class T> struct array_probe{T value[1];};
template<std::size_t I,class T,class From> struct candidate {
    static std::integral_constant<std::size_t,I> choose(T)
        requires requires{array_probe<T>{{std::declval<From>()}};};
};
template<class From,class Sequence,class... T> struct overloads;
template<class From,std::size_t... I,class... T>
struct overloads<From,std::index_sequence<I...>,T...>:candidate<I,T,From>... {
    using candidate<I,T,From>::choose...;
};
template<class From,class Void,class... T> struct selected:std::integral_constant<std::size_t,std::variant_npos>{};
template<class From,class... T>
struct selected<From,std::void_t<decltype(overloads<From,std::index_sequence_for<T...>,T...>::choose(std::declval<From>()))>,T...>
    :decltype(overloads<From,std::index_sequence_for<T...>,T...>::choose(std::declval<From>())){};
template<std::size_t I,class... T> struct selected_type{using type=nth_t<I,T...>;};
template<class... T> struct selected_type<std::variant_npos,T...>{using type=void;};
template<class... T> union storage;
template<> union storage<> {
    unsigned char empty;
    constexpr storage()noexcept:empty(0){}
};
template<class H,class... T> union storage<H,T...> {
    unsigned char empty;
    H head;
    storage<T...> tail;
    constexpr storage()noexcept:empty(0){}
    template<class... A>constexpr explicit storage(std::in_place_index_t<0>,A&&... a):head(std::forward<A>(a)...){}
    template<std::size_t I,class... A>requires(I>0)
    constexpr explicit storage(std::in_place_index_t<I>,A&&... a)
        :tail(std::in_place_index<I-1>,std::forward<A>(a)...){}
    constexpr storage(const storage&)=default;
    constexpr storage(storage&&)=default;
    constexpr storage& operator=(const storage&)=default;
    constexpr storage& operator=(storage&&)=default;
    constexpr ~storage()requires(std::is_trivially_destructible_v<H> && (std::is_trivially_destructible_v<T>&&...))=default;
    constexpr ~storage()requires(!(std::is_trivially_destructible_v<H> && (std::is_trivially_destructible_v<T>&&...))){}
};
template<std::size_t I,class H,class... T>constexpr auto& access(storage<H,T...>& value)noexcept{
    if constexpr(I==0)return value.head;else return access<I-1>(value.tail);
}
template<std::size_t I,class H,class... T>constexpr const auto& access(const storage<H,T...>& value)noexcept{
    if constexpr(I==0)return value.head;else return access<I-1>(value.tail);
}
template<std::size_t I,class H,class... T,class... A>
constexpr auto& construct(storage<H,T...>& target,A&&... a){
    if constexpr(I==0)return *std::construct_at(std::addressof(target.head),std::forward<A>(a)...);
    else{
        std::construct_at(std::addressof(target.tail));
        return construct<I-1>(target.tail,std::forward<A>(a)...);
    }
}
template<class R,class F,class... A>constexpr R invoke_as(F&& f,A&&... a){
    if constexpr(std::is_void_v<R>){std::__invoke(std::forward<F>(f),std::forward<A>(a)...);return;}
    else return std::__invoke(std::forward<F>(f),std::forward<A>(a)...);
}
template<std::size_t I,class R,class V,class F>constexpr R one(V&& value,F&& f){
    if(value.index()==I)return invoke_as<R>(std::forward<F>(f),std::forward<V>(value).template __cx_get<I>());
    if constexpr(I+1<std::variant_size_v<std::remove_cvref_t<V>>)
        return one<I+1,R>(std::forward<V>(value),std::forward<F>(f));
    else __builtin_trap();
}
template<class R,class F>constexpr R all(F&& f){return invoke_as<R>(std::forward<F>(f));}
template<class R,class F,class V,class... Rest>constexpr R all(F&& f,V&& value,Rest&&... rest){
    return one<0,R>(std::forward<V>(value),[&](auto&& head)->R{
        auto bind=[&](auto&&... tail)->R{
            return invoke_as<R>(std::forward<F>(f),std::forward<decltype(head)>(head),
                                std::forward<decltype(tail)>(tail)...);
        };
        return all<R>(bind,std::forward<Rest>(rest)...);
    });
}

template<class T,unsigned Operation>inline constexpr bool relation_available=[]{
    if constexpr(Operation==0)return requires(const T& a){bool(a==a);};
    else if constexpr(Operation==1)return requires(const T& a){bool(a<a);};
    else if constexpr(Operation==2)return requires(const T& a){bool(a>a);};
    else if constexpr(Operation==3)return requires(const T& a){bool(a<=a);};
    else return requires(const T& a){bool(a>=a);};
}();

template<std::size_t I,unsigned Operation,class V>constexpr bool relation(const V& a,const V& b){
    if(a.index()==I){
        if constexpr(Operation==0)return a.template __cx_get<I>()==b.template __cx_get<I>();
        if constexpr(Operation==1)return a.template __cx_get<I>()<b.template __cx_get<I>();
        if constexpr(Operation==2)return a.template __cx_get<I>()>b.template __cx_get<I>();
        if constexpr(Operation==3)return a.template __cx_get<I>()<=b.template __cx_get<I>();
        if constexpr(Operation==4)return a.template __cx_get<I>()>=b.template __cx_get<I>();
    }
    if constexpr(I+1<std::variant_size_v<V>)return relation<I+1,Operation>(a,b);
    else __builtin_trap();
}
template<std::size_t I,class R,class V>constexpr R comparison(const V& a,const V& b){
    if(a.index()==I)return a.template __cx_get<I>()<=>b.template __cx_get<I>();
    if constexpr(I+1<std::variant_size_v<V>)return comparison<I+1,R>(a,b);
    else __builtin_trap();
}
}
namespace std {
template<size_t I,class... T>struct variant_alternative<I,variant<T...>>{
    static_assert(I<sizeof...(T));using type=cx::detail::variant::nth_t<I,T...>;
};
template<size_t I,class T>struct variant_alternative<I,const T>{using type=add_const_t<variant_alternative_t<I,T>>;};
template<size_t I,class T>struct variant_alternative<I,volatile T>{using type=add_volatile_t<variant_alternative_t<I,T>>;};
template<size_t I,class T>struct variant_alternative<I,const volatile T>{using type=add_cv_t<variant_alternative_t<I,T>>;};
template<class... T>class variant{
    static_assert(sizeof...(T)>0 && (is_object_v<T>&&...) && (!is_array_v<T>&&...) && (is_destructible_v<T>&&...));
    using first=cx::detail::variant::nth_t<0,T...>;
    cx::detail::variant::storage<T...> storage_;
    size_t index_=variant_npos;
    template<size_t I=0>constexpr void destroy(){
        if(index_==I)std::destroy_at(std::addressof(cx::detail::variant::access<I>(storage_)));
        else if constexpr(I+1<sizeof...(T))destroy<I+1>();
    }
    constexpr void reset(){
        if(index_!=variant_npos){destroy();index_=variant_npos;}
    }
    template<size_t I=0,class V>constexpr void construct_from(V&& other){
        if(other.index()==I){
            cx::detail::variant::construct<I>(storage_,std::forward<V>(other).template __cx_get<I>());
            index_=I;
        }else if constexpr(I+1<sizeof...(T))construct_from<I+1>(std::forward<V>(other));
    }
    template<size_t I=0,class V>constexpr void assign_from(V&& other){
        if(other.index()==I){
            __cx_get<I>()=std::forward<V>(other).template __cx_get<I>();
        }else if constexpr(I+1<sizeof...(T))assign_from<I+1>(std::forward<V>(other));
    }
    template<size_t I=0>constexpr void swap_same(variant& other){
        if(index_==I){using std::swap;swap(__cx_get<I>(),other.template __cx_get<I>());}
        else if constexpr(I+1<sizeof...(T))swap_same<I+1>(other);
    }
public:
    constexpr variant()noexcept(is_nothrow_default_constructible_v<first>)requires is_default_constructible_v<first>
        :storage_(in_place_index<0>),index_(0){}
    constexpr variant(const variant&)requires(is_trivially_copy_constructible_v<T>&&...)=default;
    constexpr variant(const variant& other)requires((is_copy_constructible_v<T>&&...) &&
        !(is_trivially_copy_constructible_v<T>&&...)){
        if(!other.valueless_by_exception())construct_from(other);
    }
    constexpr variant(const variant&)requires(!(is_copy_constructible_v<T>&&...))=delete;
    constexpr variant(variant&&)requires(is_trivially_move_constructible_v<T>&&...)=default;
    constexpr variant(variant&& other)noexcept((is_nothrow_move_constructible_v<T>&&...))
        requires((is_move_constructible_v<T>&&...) && !(is_trivially_move_constructible_v<T>&&...)){
        if(!other.valueless_by_exception())construct_from(std::move(other));
    }
    constexpr variant(variant&&)requires(!(is_move_constructible_v<T>&&...))=delete;
    template<size_t I,class... A>requires(I<sizeof...(T) && is_constructible_v<variant_alternative_t<I,variant>,A...>)
    constexpr explicit variant(in_place_index_t<I>,A&&... a)
        noexcept(is_nothrow_constructible_v<variant_alternative_t<I,variant>,A...>)
        :storage_(in_place_index<I>,std::forward<A>(a)...),index_(I){}
    template<size_t I,class U,class... A>requires(I<sizeof...(T) &&
        is_constructible_v<variant_alternative_t<I,variant>,initializer_list<U>&,A...>)
    constexpr explicit variant(in_place_index_t<I>,initializer_list<U> list,A&&... a)
        :storage_(in_place_index<I>,list,std::forward<A>(a)...),index_(I){}
    template<class U,class... A>requires(cx::detail::variant::count<U,T...> == 1 && is_constructible_v<U,A...>)
    constexpr explicit variant(in_place_type_t<U>,A&&... a)
        :variant(in_place_index<cx::detail::variant::find<U,0,T...>::value>,std::forward<A>(a)...){}
    template<class U,class V,class... A>requires(cx::detail::variant::count<U,T...> == 1 &&
        is_constructible_v<U,initializer_list<V>&,A...>)
    constexpr explicit variant(in_place_type_t<U>,initializer_list<V> list,A&&... a)
        :variant(in_place_index<cx::detail::variant::find<U,0,T...>::value>,list,std::forward<A>(a)...){}
    template<class U,size_t I=cx::detail::variant::selected<U,void,T...>::value,
             class A=typename cx::detail::variant::selected_type<I,T...>::type>
        requires(!is_same_v<remove_cvref_t<U>,variant> &&
                 !cx::detail::variant::is_in_place<remove_cvref_t<U>> &&
                 I<sizeof...(T) && is_constructible_v<A,U>)
    constexpr variant(U&& value)noexcept(is_nothrow_constructible_v<A,U>)
        :storage_(in_place_index<I>,std::forward<U>(value)),index_(I){}
    constexpr ~variant()requires(is_trivially_destructible_v<T>&&...)=default;
    constexpr ~variant()requires(!(is_trivially_destructible_v<T>&&...)){reset();}
    constexpr variant& operator=(const variant&)requires((is_trivially_copy_constructible_v<T>&&...) &&
        (is_trivially_copy_assignable_v<T>&&...) && (is_trivially_destructible_v<T>&&...))=default;
    constexpr variant& operator=(const variant& other)requires((is_copy_constructible_v<T>&&...) &&
        (is_copy_assignable_v<T>&&...) && !((is_trivially_copy_constructible_v<T>&&...) &&
        (is_trivially_copy_assignable_v<T>&&...) && (is_trivially_destructible_v<T>&&...))){
        if(this!=std::addressof(other)){
            if(other.valueless_by_exception())reset();
            else if(index_==other.index_)assign_from(other);
            else{reset();construct_from(other);}
        }return *this;
    }
    constexpr variant& operator=(const variant&)requires(!(is_copy_constructible_v<T>&&...) ||
        !(is_copy_assignable_v<T>&&...))=delete;
    constexpr variant& operator=(variant&&)requires((is_trivially_move_constructible_v<T>&&...) &&
        (is_trivially_move_assignable_v<T>&&...) && (is_trivially_destructible_v<T>&&...))=default;
    constexpr variant& operator=(variant&& other)noexcept((is_nothrow_move_constructible_v<T>&&...) &&
        (is_nothrow_move_assignable_v<T>&&...))requires((is_move_constructible_v<T>&&...) &&
        (is_move_assignable_v<T>&&...) && !((is_trivially_move_constructible_v<T>&&...) &&
        (is_trivially_move_assignable_v<T>&&...) && (is_trivially_destructible_v<T>&&...))){
        if(this!=std::addressof(other)){
            if(other.valueless_by_exception())reset();
            else if(index_==other.index_)assign_from(std::move(other));
            else{reset();construct_from(std::move(other));}
        }return *this;
    }
    constexpr variant& operator=(variant&&)requires(!(is_move_constructible_v<T>&&...) ||
        !(is_move_assignable_v<T>&&...))=delete;
    template<class U,size_t I=cx::detail::variant::selected<U,void,T...>::value,
             class A=typename cx::detail::variant::selected_type<I,T...>::type>
        requires(!is_same_v<remove_cvref_t<U>,variant> && I<sizeof...(T) &&
                 is_constructible_v<A,U> && is_assignable_v<A&,U>)
    constexpr variant& operator=(U&& value){
        if(index_==I)__cx_get<I>()=std::forward<U>(value);
        else emplace<I>(std::forward<U>(value));
        return *this;
    }
    constexpr size_t index()const noexcept{return index_;}
    constexpr bool valueless_by_exception()const noexcept{return index_==variant_npos;}
    template<size_t I>constexpr variant_alternative_t<I,variant>& __cx_get()& noexcept{
        if(index_!=I)__builtin_trap();return cx::detail::variant::access<I>(storage_);
    }
    template<size_t I>constexpr const variant_alternative_t<I,variant>& __cx_get()const& noexcept{
        if(index_!=I)__builtin_trap();return cx::detail::variant::access<I>(storage_);
    }
    template<size_t I>constexpr variant_alternative_t<I,variant>&& __cx_get()&& noexcept{
        return std::move(this->template __cx_get<I>());
    }
    template<size_t I>constexpr const variant_alternative_t<I,variant>&& __cx_get()const&& noexcept{
        return std::move(this->template __cx_get<I>());
    }
    template<size_t I,class... A>requires(I<sizeof...(T) && is_constructible_v<variant_alternative_t<I,variant>,A...>)
    constexpr variant_alternative_t<I,variant>& emplace(A&&... a){
        reset();auto& result=cx::detail::variant::construct<I>(storage_,std::forward<A>(a)...);
        index_=I;return result;
    }
    template<size_t I,class U,class... A>requires(I<sizeof...(T) &&
        is_constructible_v<variant_alternative_t<I,variant>,initializer_list<U>&,A...>)
    constexpr variant_alternative_t<I,variant>& emplace(initializer_list<U> list,A&&... a){
        reset();auto& result=cx::detail::variant::construct<I>(storage_,list,std::forward<A>(a)...);
        index_=I;return result;
    }
    template<class U,class... A>requires(cx::detail::variant::count<U,T...> == 1 && is_constructible_v<U,A...>)
    constexpr U& emplace(A&&... a){return emplace<cx::detail::variant::find<U,0,T...>::value>(std::forward<A>(a)...);}
    template<class U,class V,class... A>requires(cx::detail::variant::count<U,T...> == 1 &&
        is_constructible_v<U,initializer_list<V>&,A...>)
    constexpr U& emplace(initializer_list<V> list,A&&... a){
        return emplace<cx::detail::variant::find<U,0,T...>::value>(list,std::forward<A>(a)...);
    }
    constexpr void swap(variant& other)noexcept((is_nothrow_move_constructible_v<T>&&...) &&
        (is_nothrow_swappable_v<T>&&...))requires((is_move_constructible_v<T>&&...) && (is_swappable_v<T>&&...)){
        if(this==std::addressof(other))return;
        if(index_==other.index_){if(index_!=variant_npos)swap_same(other);return;}
        variant temporary(std::move(*this));
        reset();
        if(!other.valueless_by_exception())construct_from(std::move(other));
        other.reset();
        if(!temporary.valueless_by_exception())other.construct_from(std::move(temporary));
    }
};
template<size_t I,class... T>constexpr variant_alternative_t<I,variant<T...>>& get(variant<T...>& value){
    return value.template __cx_get<I>();
}
template<size_t I,class... T>constexpr const variant_alternative_t<I,variant<T...>>& get(const variant<T...>& value){
    return value.template __cx_get<I>();
}
template<size_t I,class... T>constexpr variant_alternative_t<I,variant<T...>>&& get(variant<T...>&& value){
    return std::move(value).template __cx_get<I>();
}
template<size_t I,class... T>constexpr const variant_alternative_t<I,variant<T...>>&& get(const variant<T...>&& value){
    return std::move(value).template __cx_get<I>();
}
template<class U,class... T>constexpr U& get(variant<T...>& value){
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return std::get<cx::detail::variant::find<U,0,T...>::value>(value);
}
template<class U,class... T>constexpr const U& get(const variant<T...>& value){
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return std::get<cx::detail::variant::find<U,0,T...>::value>(value);
}
template<class U,class... T>constexpr U&& get(variant<T...>&& value){
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return std::get<cx::detail::variant::find<U,0,T...>::value>(std::move(value));
}
template<class U,class... T>constexpr const U&& get(const variant<T...>&& value){
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return std::get<cx::detail::variant::find<U,0,T...>::value>(std::move(value));
}
template<size_t I,class... T>constexpr add_pointer_t<variant_alternative_t<I,variant<T...>>> get_if(variant<T...>* value)noexcept{
    return value && value->index()==I?std::addressof(value->template __cx_get<I>()):nullptr;
}
template<size_t I,class... T>constexpr add_pointer_t<const variant_alternative_t<I,variant<T...>>> get_if(const variant<T...>* value)noexcept{
    return value && value->index()==I?std::addressof(value->template __cx_get<I>()):nullptr;
}
template<class U,class... T>constexpr U* get_if(variant<T...>* value)noexcept{
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return std::get_if<cx::detail::variant::find<U,0,T...>::value>(value);
}
template<class U,class... T>constexpr const U* get_if(const variant<T...>* value)noexcept{
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return std::get_if<cx::detail::variant::find<U,0,T...>::value>(value);
}
template<class U,class... T>constexpr bool holds_alternative(const variant<T...>& value)noexcept{
    static_assert(cx::detail::variant::count<U,T...> == 1);
    return value.index()==cx::detail::variant::find<U,0,T...>::value;
}
template<class Visitor,class... V>requires(cx::detail::variant::usable_variant<V>&&...)
constexpr decltype(auto) visit(Visitor&& visitor,V&&... value){
    if((cx::detail::variant::as_variant(value).valueless_by_exception()||...))__builtin_trap();
    using R=invoke_result_t<Visitor,decltype(cx::detail::variant::as_variant(std::forward<V>(value)).template __cx_get<0>())...>;
    auto exact=[&](auto&&... a)->R{
        static_assert(is_same_v<R,invoke_result_t<Visitor,decltype(a)...>>,
                      "visit requires the same result type and value category for every alternative");
        return cx::detail::variant::invoke_as<R>(std::forward<Visitor>(visitor),std::forward<decltype(a)>(a)...);
    };
    return cx::detail::variant::all<R>(exact,cx::detail::variant::as_variant(std::forward<V>(value))...);
}
template<class R,class Visitor,class... V>requires(cx::detail::variant::usable_variant<V>&&...)
constexpr R visit(Visitor&& visitor,V&&... value){
    if((cx::detail::variant::as_variant(value).valueless_by_exception()||...))__builtin_trap();
    return cx::detail::variant::all<R>(std::forward<Visitor>(visitor),cx::detail::variant::as_variant(std::forward<V>(value))...);
}
template<class... T>constexpr void swap(variant<T...>& a,variant<T...>& b)
    noexcept(noexcept(a.swap(b)))requires requires{a.swap(b);}{a.swap(b);}
template<class... T>requires(cx::detail::variant::relation_available<T,0>&&...)
constexpr bool operator==(const variant<T...>& a,const variant<T...>& b){
    if(a.index()!=b.index())return false;
    return a.valueless_by_exception() || cx::detail::variant::relation<0,0>(a,b);
}
template<class... T>requires(cx::detail::variant::relation_available<T,1>&&...)
constexpr bool operator<(const variant<T...>& a,const variant<T...>& b){
    if(b.valueless_by_exception())return false;
    if(a.valueless_by_exception())return true;
    return a.index()!=b.index()?a.index()<b.index():cx::detail::variant::relation<0,1>(a,b);
}
template<class... T>requires(cx::detail::variant::relation_available<T,2>&&...)
constexpr bool operator>(const variant<T...>& a,const variant<T...>& b){
    if(a.valueless_by_exception())return false;
    if(b.valueless_by_exception())return true;
    return a.index()!=b.index()?a.index()>b.index():cx::detail::variant::relation<0,2>(a,b);
}
template<class... T>requires(cx::detail::variant::relation_available<T,3>&&...)
constexpr bool operator<=(const variant<T...>& a,const variant<T...>& b){
    if(a.valueless_by_exception())return true;
    if(b.valueless_by_exception())return false;
    return a.index()!=b.index()?a.index()<b.index():cx::detail::variant::relation<0,3>(a,b);
}
template<class... T>requires(cx::detail::variant::relation_available<T,4>&&...)
constexpr bool operator>=(const variant<T...>& a,const variant<T...>& b){
    if(b.valueless_by_exception())return true;
    if(a.valueless_by_exception())return false;
    return a.index()!=b.index()?a.index()>b.index():cx::detail::variant::relation<0,4>(a,b);
}
template<class... T>requires(three_way_comparable<T>&&...)
constexpr common_comparison_category_t<compare_three_way_result_t<T>...>
operator<=>(const variant<T...>& a,const variant<T...>& b){
    using R=common_comparison_category_t<compare_three_way_result_t<T>...>;
    if(a.valueless_by_exception() && b.valueless_by_exception())return R::equivalent;
    if(a.valueless_by_exception())return R::less;
    if(b.valueless_by_exception())return R::greater;
    if(a.index()!=b.index())return a.index()<b.index()?R::less:R::greater;
    return cx::detail::variant::comparison<0,R>(a,b);
}
}
