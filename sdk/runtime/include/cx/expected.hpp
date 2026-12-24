// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/expected.hpp is the freestanding result; use <expected> when hosted"
#endif
#ifndef _GLIBCXX_EXPECTED
#define _GLIBCXX_EXPECTED 1
#endif
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>
#include <bits/invoke.h>
#include <bits/stl_construct.h>
namespace std{
struct unexpect_t{explicit constexpr unexpect_t()=default;};
inline constexpr unexpect_t unexpect{};
template<class E>class unexpected;
template<class T,class E>class expected;
}
namespace cx::detail::expected{
template<class>inline constexpr bool is_expected=false;
template<class T,class E>inline constexpr bool is_expected<std::expected<T,E>> = true;
template<class>inline constexpr bool is_unexpected=false;
template<class E>inline constexpr bool is_unexpected<std::unexpected<E>> = true;
template<class E>inline constexpr bool valid_error=std::is_object_v<E> && !std::is_array_v<E> &&
    !std::is_const_v<E> && !std::is_volatile_v<E> && !is_unexpected<E> && std::is_destructible_v<E>;
struct invoke_value{};
struct invoke_error{};
template<class T,class E>union storage{
    unsigned char empty;
    T value;
    E error;
    constexpr storage()noexcept:empty(0){}
    template<class... A>constexpr explicit storage(std::in_place_t,A&&... a):value(std::forward<A>(a)...){}
    template<class... A>constexpr explicit storage(std::unexpect_t,A&&... a):error(std::forward<A>(a)...){}
    template<class F,class... A>constexpr explicit storage(invoke_value,F&& f,A&&... a)
        :value(std::__invoke(std::forward<F>(f),std::forward<A>(a)...)){}
    template<class F,class... A>constexpr explicit storage(invoke_error,F&& f,A&&... a)
        :error(std::__invoke(std::forward<F>(f),std::forward<A>(a)...)){}
    constexpr storage(const storage&)=default;
    constexpr storage(storage&&)=default;
    constexpr storage& operator=(const storage&)=default;
    constexpr storage& operator=(storage&&)=default;
    constexpr ~storage()requires(std::is_trivially_destructible_v<T> && std::is_trivially_destructible_v<E>)=default;
    constexpr ~storage()requires(!(std::is_trivially_destructible_v<T> && std::is_trivially_destructible_v<E>)){}
};
template<class E>union void_storage{
    unsigned char empty;
    E error;
    constexpr void_storage()noexcept:empty(0){}
    template<class... A>constexpr explicit void_storage(std::unexpect_t,A&&... a):error(std::forward<A>(a)...){}
    template<class F,class... A>constexpr explicit void_storage(invoke_error,F&& f,A&&... a)
        :error(std::__invoke(std::forward<F>(f),std::forward<A>(a)...)){}
    constexpr void_storage(const void_storage&)=default;
    constexpr void_storage(void_storage&&)=default;
    constexpr void_storage& operator=(const void_storage&)=default;
    constexpr void_storage& operator=(void_storage&&)=default;
    constexpr ~void_storage()requires std::is_trivially_destructible_v<E> = default;
    constexpr ~void_storage()requires(!std::is_trivially_destructible_v<E>){}
};
template<class New,class Old,class... A>
constexpr void reinitialize(New* target,Old* previous,A&&... a){
    if constexpr(std::is_nothrow_constructible_v<New,A...>){
        std::destroy_at(previous);std::construct_at(target,std::forward<A>(a)...);
    }else if constexpr(std::is_nothrow_move_constructible_v<New>){
        New temporary(std::forward<A>(a)...);
        std::destroy_at(previous);std::construct_at(target,std::move(temporary));
    }else{
        static_assert(std::is_nothrow_move_constructible_v<Old>);
        Old temporary(std::move(*previous));std::destroy_at(previous);
#if defined(__cpp_exceptions)
        try{std::construct_at(target,std::forward<A>(a)...);}
        catch(...){std::construct_at(previous,std::move(temporary));throw;}
#else
        static_cast<void>(temporary);
        std::construct_at(target,std::forward<A>(a)...);
#endif
    }
}
template<class T,class U,class G>inline constexpr bool consumes_expected=
    std::is_constructible_v<T,std::expected<U,G>&> || std::is_constructible_v<T,const std::expected<U,G>&> ||
    std::is_constructible_v<T,std::expected<U,G>&&> || std::is_constructible_v<T,const std::expected<U,G>&&>;
struct monad{
    template<class Self,class F>static constexpr auto and_then(Self&& self,F&& f){
        using X=std::remove_cvref_t<Self>;using T=typename X::value_type;using E=typename X::error_type;
        if constexpr(std::is_void_v<T>){
            using R=std::remove_cvref_t<std::invoke_result_t<F>>;
            static_assert(is_expected<R> && std::is_same_v<typename R::error_type,E>);
            if(self)return std::__invoke(std::forward<F>(f));
            return R(std::unexpect,std::forward<Self>(self).error());
        }else{
            using R=std::remove_cvref_t<std::invoke_result_t<F,decltype(*std::forward<Self>(self))>>;
            static_assert(is_expected<R> && std::is_same_v<typename R::error_type,E>);
            if(self)return std::__invoke(std::forward<F>(f),*std::forward<Self>(self));
            return R(std::unexpect,std::forward<Self>(self).error());
        }
    }
    template<class Self,class F>static constexpr auto or_else(Self&& self,F&& f){
        using X=std::remove_cvref_t<Self>;using T=typename X::value_type;
        using R=std::remove_cvref_t<std::invoke_result_t<F,decltype(std::forward<Self>(self).error())>>;
        static_assert(is_expected<R> && std::is_same_v<typename R::value_type,T>);
        if(!self)return std::__invoke(std::forward<F>(f),std::forward<Self>(self).error());
        if constexpr(std::is_void_v<T>)return R{};
        else return R(std::in_place,*std::forward<Self>(self));
    }
    template<class Self,class F>static constexpr auto transform(Self&& self,F&& f){
        using X=std::remove_cvref_t<Self>;using T=typename X::value_type;using E=typename X::error_type;
        if constexpr(std::is_void_v<T>){
            using U=std::remove_cv_t<std::invoke_result_t<F>>;using R=std::expected<U,E>;
            if(!self)return R(std::unexpect,std::forward<Self>(self).error());
            if constexpr(std::is_void_v<U>){std::__invoke(std::forward<F>(f));return R{};}
            else return R(invoke_value{},std::forward<F>(f));
        }else{
            using U=std::remove_cv_t<std::invoke_result_t<F,decltype(*std::forward<Self>(self))>>;using R=std::expected<U,E>;
            if(!self)return R(std::unexpect,std::forward<Self>(self).error());
            if constexpr(std::is_void_v<U>){std::__invoke(std::forward<F>(f),*std::forward<Self>(self));return R{};}
            else return R(invoke_value{},std::forward<F>(f),*std::forward<Self>(self));
        }
    }
    template<class Self,class F>static constexpr auto transform_error(Self&& self,F&& f){
        using X=std::remove_cvref_t<Self>;using T=typename X::value_type;
        using G=std::remove_cv_t<std::invoke_result_t<F,decltype(std::forward<Self>(self).error())>>;
        using R=std::expected<T,G>;
        if(!self)return R(invoke_error{},std::forward<F>(f),std::forward<Self>(self).error());
        if constexpr(std::is_void_v<T>)return R{};
        else return R(std::in_place,*std::forward<Self>(self));
    }
};
template<class T,class U>inline constexpr bool equality=[]{
    if constexpr(std::is_void_v<T> || std::is_void_v<U>)return std::is_void_v<T> && std::is_void_v<U>;
    else return requires(const T& a,const U& b){bool(a==b);};
}();
}
namespace std{
template<class E>class unexpected{
    static_assert(cx::detail::expected::valid_error<E>);
    E error_;
public:
    constexpr unexpected(const unexpected&)=default;
    constexpr unexpected(unexpected&&)=default;
    constexpr unexpected& operator=(const unexpected&)=default;
    constexpr unexpected& operator=(unexpected&&)=default;
    template<class G=E>requires(!is_same_v<remove_cvref_t<G>,unexpected> &&
        !is_same_v<remove_cvref_t<G>,in_place_t> && is_constructible_v<E,G>)
    constexpr explicit unexpected(G&& error)noexcept(is_nothrow_constructible_v<E,G>):error_(std::forward<G>(error)){}
    template<class... A>requires is_constructible_v<E,A...>
    constexpr explicit unexpected(in_place_t,A&&... a):error_(std::forward<A>(a)...){}
    template<class U,class... A>requires is_constructible_v<E,initializer_list<U>&,A...>
    constexpr explicit unexpected(in_place_t,initializer_list<U> list,A&&... a):error_(list,std::forward<A>(a)...){}
    constexpr const E& error()const& noexcept{return error_;}
    constexpr E& error()& noexcept{return error_;}
    constexpr const E&& error()const&& noexcept{return std::move(error_);}
    constexpr E&& error()&& noexcept{return std::move(error_);}
    constexpr void swap(unexpected& other)noexcept(is_nothrow_swappable_v<E>)requires is_swappable_v<E>{
        using std::swap;swap(error_,other.error_);
    }
};
template<class E>unexpected(E)->unexpected<E>;
template<class E,class G>requires requires(const E& e,const G& g){bool(e==g);}
constexpr bool operator==(const unexpected<E>& a,const unexpected<G>& b){return a.error()==b.error();}
template<class E>constexpr void swap(unexpected<E>& a,unexpected<E>& b)
    noexcept(noexcept(a.swap(b)))requires requires{a.swap(b);}{a.swap(b);}
template<class T,class E>class expected{
    static_assert(is_object_v<T> && !is_array_v<T> && is_destructible_v<T> &&
        !cx::detail::expected::is_unexpected<remove_cv_t<T>> &&
        !is_same_v<remove_cv_t<T>,in_place_t> && !is_same_v<remove_cv_t<T>,unexpect_t>);
    static_assert(cx::detail::expected::valid_error<E>);
    template<class,class>friend class expected;
    friend struct cx::detail::expected::monad;
    cx::detail::expected::storage<T,E> storage_;
    bool has_=true;
    constexpr void need_value()const noexcept{if(!has_)__builtin_trap();}
    constexpr void need_error()const noexcept{if(has_)__builtin_trap();}
    template<class F,class... A>constexpr expected(cx::detail::expected::invoke_value tag,F&& f,A&&... a)
        :storage_(tag,std::forward<F>(f),std::forward<A>(a)...),has_(true){}
    template<class F,class... A>constexpr expected(cx::detail::expected::invoke_error tag,F&& f,A&&... a)
        :storage_(tag,std::forward<F>(f),std::forward<A>(a)...),has_(false){}
    template<class U>constexpr void assign_value(U&& value){
        if(has_)storage_.value=std::forward<U>(value);
        else{cx::detail::expected::reinitialize(std::addressof(storage_.value),std::addressof(storage_.error),std::forward<U>(value));has_=true;}
    }
    template<class G>constexpr void assign_error(G&& error){
        if(!has_)storage_.error=std::forward<G>(error);
        else{cx::detail::expected::reinitialize(std::addressof(storage_.error),std::addressof(storage_.value),std::forward<G>(error));has_=false;}
    }
    constexpr void mixed_swap(expected& other){
        if constexpr(is_nothrow_move_constructible_v<E>){
            E temporary(std::move(other.storage_.error));std::destroy_at(std::addressof(other.storage_.error));
#if defined(__cpp_exceptions)
            try{std::construct_at(std::addressof(other.storage_.value),std::move(storage_.value));}
            catch(...){std::construct_at(std::addressof(other.storage_.error),std::move(temporary));throw;}
#else
            std::construct_at(std::addressof(other.storage_.value),std::move(storage_.value));
#endif
            std::destroy_at(std::addressof(storage_.value));std::construct_at(std::addressof(storage_.error),std::move(temporary));
        }else{
            T temporary(std::move(storage_.value));std::destroy_at(std::addressof(storage_.value));
#if defined(__cpp_exceptions)
            try{std::construct_at(std::addressof(storage_.error),std::move(other.storage_.error));}
            catch(...){std::construct_at(std::addressof(storage_.value),std::move(temporary));throw;}
#else
            std::construct_at(std::addressof(storage_.error),std::move(other.storage_.error));
#endif
            std::destroy_at(std::addressof(other.storage_.error));std::construct_at(std::addressof(other.storage_.value),std::move(temporary));
        }
        has_=false;other.has_=true;
    }
public:
    using value_type=T;using error_type=E;using unexpected_type=unexpected<E>;
    template<class U>using rebind=expected<U,E>;
    constexpr expected()noexcept(is_nothrow_default_constructible_v<T>)requires is_default_constructible_v<T>:storage_(in_place){}
    constexpr expected(const expected&)requires(is_trivially_copy_constructible_v<T> && is_trivially_copy_constructible_v<E>)=default;
    constexpr expected(const expected& other)requires(is_copy_constructible_v<T> && is_copy_constructible_v<E> &&
        !(is_trivially_copy_constructible_v<T> && is_trivially_copy_constructible_v<E>)):has_(other.has_){
        if(has_)std::construct_at(std::addressof(storage_.value),*other);
        else std::construct_at(std::addressof(storage_.error),other.error());
    }
    constexpr expected(const expected&)requires(!is_copy_constructible_v<T> || !is_copy_constructible_v<E>)=delete;
    constexpr expected(expected&&)requires(is_trivially_move_constructible_v<T> && is_trivially_move_constructible_v<E>)=default;
    constexpr expected(expected&& other)noexcept(is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E>)
        requires(is_move_constructible_v<T> && is_move_constructible_v<E> &&
        !(is_trivially_move_constructible_v<T> && is_trivially_move_constructible_v<E>)):has_(other.has_){
        if(has_)std::construct_at(std::addressof(storage_.value),*std::move(other));
        else std::construct_at(std::addressof(storage_.error),std::move(other).error());
    }
    constexpr expected(expected&&)requires(!is_move_constructible_v<T> || !is_move_constructible_v<E>)=delete;
    template<class U=T>requires(!is_same_v<remove_cvref_t<U>,expected> &&
        !cx::detail::expected::is_unexpected<remove_cvref_t<U>> &&
        !is_same_v<remove_cvref_t<U>,in_place_t> && !is_same_v<remove_cvref_t<U>,unexpect_t> &&
        !(is_same_v<remove_cv_t<T>,bool> && cx::detail::expected::is_expected<remove_cvref_t<U>>) &&
        is_constructible_v<T,U>)
    constexpr explicit(!is_convertible_v<U,T>)expected(U&& value)noexcept(is_nothrow_constructible_v<T,U>)
        :storage_(in_place,std::forward<U>(value)){}
    template<class... A>requires is_constructible_v<T,A...>
    constexpr explicit expected(in_place_t,A&&... a):storage_(in_place,std::forward<A>(a)...){}
    template<class U,class... A>requires is_constructible_v<T,initializer_list<U>&,A...>
    constexpr explicit expected(in_place_t,initializer_list<U> list,A&&... a):storage_(in_place,list,std::forward<A>(a)...){}
    template<class... A>requires is_constructible_v<E,A...>
    constexpr explicit expected(unexpect_t,A&&... a):storage_(unexpect,std::forward<A>(a)...),has_(false){}
    template<class U,class... A>requires is_constructible_v<E,initializer_list<U>&,A...>
    constexpr explicit expected(unexpect_t,initializer_list<U> list,A&&... a):storage_(unexpect,list,std::forward<A>(a)...),has_(false){}
    template<class G>requires is_constructible_v<E,const G&>
    constexpr explicit(!is_convertible_v<const G&,E>)expected(const unexpected<G>& error):storage_(unexpect,error.error()),has_(false){}
    template<class G>requires is_constructible_v<E,G>
    constexpr explicit(!is_convertible_v<G,E>)expected(unexpected<G>&& error):storage_(unexpect,std::move(error).error()),has_(false){}
    template<class U,class G>requires(!is_void_v<U> && is_constructible_v<T,const U&> && is_constructible_v<E,const G&> &&
        (is_same_v<remove_cv_t<T>,bool> || !cx::detail::expected::consumes_expected<T,U,G>))
    constexpr explicit(!is_convertible_v<const U&,T> || !is_convertible_v<const G&,E>)
    expected(const expected<U,G>& other):has_(other.has_value()){
        if(has_)std::construct_at(std::addressof(storage_.value),*other);
        else std::construct_at(std::addressof(storage_.error),other.error());
    }
    template<class U,class G>requires(!is_void_v<U> && is_constructible_v<T,U> && is_constructible_v<E,G> &&
        (is_same_v<remove_cv_t<T>,bool> || !cx::detail::expected::consumes_expected<T,U,G>))
    constexpr explicit(!is_convertible_v<U,T> || !is_convertible_v<G,E>)
    expected(expected<U,G>&& other):has_(other.has_value()){
        if(has_)std::construct_at(std::addressof(storage_.value),*std::move(other));
        else std::construct_at(std::addressof(storage_.error),std::move(other).error());
    }
    constexpr ~expected()requires(is_trivially_destructible_v<T> && is_trivially_destructible_v<E>)=default;
    constexpr ~expected()requires(!(is_trivially_destructible_v<T> && is_trivially_destructible_v<E>)){
        if(has_)std::destroy_at(std::addressof(storage_.value));else std::destroy_at(std::addressof(storage_.error));
    }
    constexpr expected& operator=(const expected&)requires(is_trivially_copy_constructible_v<T> &&
        is_trivially_copy_constructible_v<E> && is_trivially_copy_assignable_v<T> &&
        is_trivially_copy_assignable_v<E> && is_trivially_destructible_v<T> && is_trivially_destructible_v<E> &&
        (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>))=default;
    constexpr expected& operator=(const expected& other)requires(is_copy_constructible_v<T> && is_copy_constructible_v<E> &&
        is_copy_assignable_v<T> && is_copy_assignable_v<E> &&
        (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>) &&
        !(is_trivially_copy_constructible_v<T> && is_trivially_copy_constructible_v<E> &&
          is_trivially_copy_assignable_v<T> && is_trivially_copy_assignable_v<E> &&
          is_trivially_destructible_v<T> && is_trivially_destructible_v<E>)){
        if(this!=std::addressof(other)){if(other)assign_value(*other);else assign_error(other.error());}return *this;
    }
    constexpr expected& operator=(expected&&)requires(is_trivially_move_constructible_v<T> &&
        is_trivially_move_constructible_v<E> && is_trivially_move_assignable_v<T> &&
        is_trivially_move_assignable_v<E> && is_trivially_destructible_v<T> && is_trivially_destructible_v<E> &&
        (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>))=default;
    constexpr expected& operator=(expected&& other)noexcept(is_nothrow_move_constructible_v<T> &&
        is_nothrow_move_constructible_v<E> && is_nothrow_move_assignable_v<T> && is_nothrow_move_assignable_v<E>)
        requires(is_move_constructible_v<T> && is_move_constructible_v<E> && is_move_assignable_v<T> &&
        is_move_assignable_v<E> && (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>) &&
        !(is_trivially_move_constructible_v<T> && is_trivially_move_constructible_v<E> &&
          is_trivially_move_assignable_v<T> && is_trivially_move_assignable_v<E> &&
          is_trivially_destructible_v<T> && is_trivially_destructible_v<E>)){
        if(this!=std::addressof(other)){if(other)assign_value(*std::move(other));else assign_error(std::move(other).error());}return *this;
    }
    constexpr expected& operator=(const expected&)requires(!(is_copy_constructible_v<T> && is_copy_constructible_v<E> &&
        is_copy_assignable_v<T> && is_copy_assignable_v<E> &&
        (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>)))=delete;
    constexpr expected& operator=(expected&&)requires(!(is_move_constructible_v<T> && is_move_constructible_v<E> &&
        is_move_assignable_v<T> && is_move_assignable_v<E> &&
        (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>)))=delete;
    template<class U=T>requires(!is_same_v<remove_cvref_t<U>,expected> &&
        !cx::detail::expected::is_unexpected<remove_cvref_t<U>> && is_constructible_v<T,U> && is_assignable_v<T&,U> &&
        (is_nothrow_constructible_v<T,U> || is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>))
    constexpr expected& operator=(U&& value){assign_value(std::forward<U>(value));return *this;}
    template<class G>requires(is_constructible_v<E,const G&> && is_assignable_v<E&,const G&> &&
        (is_nothrow_constructible_v<E,const G&> || is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>))
    constexpr expected& operator=(const unexpected<G>& error){assign_error(error.error());return *this;}
    template<class G>requires(is_constructible_v<E,G> && is_assignable_v<E&,G> &&
        (is_nothrow_constructible_v<E,G> || is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>))
    constexpr expected& operator=(unexpected<G>&& error){assign_error(std::move(error).error());return *this;}
    constexpr explicit operator bool()const noexcept{return has_;}
    constexpr bool has_value()const noexcept{return has_;}
    constexpr bool has_error()const noexcept{return !has_;}
    constexpr T* operator->()noexcept{need_value();return std::addressof(storage_.value);}
    constexpr const T* operator->()const noexcept{need_value();return std::addressof(storage_.value);}
    constexpr T& operator*()& noexcept{need_value();return storage_.value;}
    constexpr const T& operator*()const& noexcept{need_value();return storage_.value;}
    constexpr T&& operator*()&& noexcept{need_value();return std::move(storage_.value);}
    constexpr const T&& operator*()const&& noexcept{need_value();return std::move(storage_.value);}
    constexpr T& value()&{return **this;}
    constexpr const T& value()const&{return **this;}
    constexpr T&& value()&&{return *std::move(*this);}
    constexpr const T&& value()const&&{return *std::move(*this);}
    constexpr E& error()& noexcept{need_error();return storage_.error;}
    constexpr const E& error()const& noexcept{need_error();return storage_.error;}
    constexpr E&& error()&& noexcept{need_error();return std::move(storage_.error);}
    constexpr const E&& error()const&& noexcept{need_error();return std::move(storage_.error);}
    template<class U>constexpr T value_or(U&& other)const& requires(is_copy_constructible_v<T> && is_convertible_v<U,T>){
        return has_?**this:static_cast<T>(std::forward<U>(other));
    }
    template<class U>constexpr T value_or(U&& other)&& requires(is_move_constructible_v<T> && is_convertible_v<U,T>){
        return has_?*std::move(*this):static_cast<T>(std::forward<U>(other));
    }
    template<class G>constexpr E error_or(G&& other)const& requires(is_copy_constructible_v<E> && is_convertible_v<G,E>){
        return has_?static_cast<E>(std::forward<G>(other)):error();
    }
    template<class G>constexpr E error_or(G&& other)&& requires(is_move_constructible_v<E> && is_convertible_v<G,E>){
        return has_?static_cast<E>(std::forward<G>(other)):std::move(*this).error();
    }
    template<class... A>requires is_nothrow_constructible_v<T,A...>
    constexpr T& emplace(A&&... a)noexcept{
        if(has_)std::destroy_at(std::addressof(storage_.value));else std::destroy_at(std::addressof(storage_.error));
        auto* result=std::construct_at(std::addressof(storage_.value),std::forward<A>(a)...);has_=true;return *result;
    }
    template<class U,class... A>requires is_nothrow_constructible_v<T,initializer_list<U>&,A...>
    constexpr T& emplace(initializer_list<U> list,A&&... a)noexcept{
        if(has_)std::destroy_at(std::addressof(storage_.value));else std::destroy_at(std::addressof(storage_.error));
        auto* result=std::construct_at(std::addressof(storage_.value),list,std::forward<A>(a)...);has_=true;return *result;
    }
    constexpr void swap(expected& other)noexcept(is_nothrow_move_constructible_v<T> && is_nothrow_move_constructible_v<E> &&
        is_nothrow_swappable_v<T> && is_nothrow_swappable_v<E>)requires(is_move_constructible_v<T> && is_move_constructible_v<E> &&
        is_swappable_v<T> && is_swappable_v<E> && (is_nothrow_move_constructible_v<T> || is_nothrow_move_constructible_v<E>)){
        if(this==std::addressof(other))return;
        if(has_ && other.has_){using std::swap;swap(storage_.value,other.storage_.value);}
        else if(!has_ && !other.has_){using std::swap;swap(storage_.error,other.storage_.error);}
        else if(has_)mixed_swap(other);else other.mixed_swap(*this);
    }
#define CX_EXPECTED_MONAD(name) \
    template<class F>constexpr auto name(F&& f)&{return cx::detail::expected::monad::name(*this,std::forward<F>(f));} \
    template<class F>constexpr auto name(F&& f)const&{return cx::detail::expected::monad::name(*this,std::forward<F>(f));} \
    template<class F>constexpr auto name(F&& f)&&{return cx::detail::expected::monad::name(std::move(*this),std::forward<F>(f));} \
    template<class F>constexpr auto name(F&& f)const&&{return cx::detail::expected::monad::name(std::move(*this),std::forward<F>(f));}
    CX_EXPECTED_MONAD(and_then)
    CX_EXPECTED_MONAD(or_else)
    CX_EXPECTED_MONAD(transform)
    CX_EXPECTED_MONAD(transform_error)
};
template<class V,class E>requires is_void_v<V> class expected<V,E>{
    static_assert(cx::detail::expected::valid_error<E>);
    template<class,class>friend class expected;
    friend struct cx::detail::expected::monad;
    cx::detail::expected::void_storage<E> storage_;
    bool has_=true;
    constexpr void need_value()const noexcept{if(!has_)__builtin_trap();}
    constexpr void need_error()const noexcept{if(has_)__builtin_trap();}
    template<class F,class... A>constexpr expected(cx::detail::expected::invoke_error tag,F&& f,A&&... a)
        :storage_(tag,std::forward<F>(f),std::forward<A>(a)...),has_(false){}
    template<class G>constexpr void assign_error(G&& error){
        if(!has_)storage_.error=std::forward<G>(error);
        else{std::construct_at(std::addressof(storage_.error),std::forward<G>(error));has_=false;}
    }
public:
    using value_type=V;using error_type=E;using unexpected_type=unexpected<E>;
    template<class U>using rebind=expected<U,E>;
    constexpr expected()noexcept=default;
    constexpr explicit expected(in_place_t)noexcept{}
    constexpr expected(const expected&)requires is_trivially_copy_constructible_v<E> =default;
    constexpr expected(const expected& other)requires(is_copy_constructible_v<E> && !is_trivially_copy_constructible_v<E>)
        :has_(other.has_){if(!has_)std::construct_at(std::addressof(storage_.error),other.error());}
    constexpr expected(const expected&)requires(!is_copy_constructible_v<E>)=delete;
    constexpr expected(expected&&)requires is_trivially_move_constructible_v<E> =default;
    constexpr expected(expected&& other)noexcept(is_nothrow_move_constructible_v<E>)
        requires(is_move_constructible_v<E> && !is_trivially_move_constructible_v<E>)
        :has_(other.has_){if(!has_)std::construct_at(std::addressof(storage_.error),std::move(other).error());}
    constexpr expected(expected&&)requires(!is_move_constructible_v<E>)=delete;
    template<class... A>requires is_constructible_v<E,A...>
    constexpr explicit expected(unexpect_t,A&&... a):storage_(unexpect,std::forward<A>(a)...),has_(false){}
    template<class U,class... A>requires is_constructible_v<E,initializer_list<U>&,A...>
    constexpr explicit expected(unexpect_t,initializer_list<U> list,A&&... a):storage_(unexpect,list,std::forward<A>(a)...),has_(false){}
    template<class G>requires is_constructible_v<E,const G&>
    constexpr explicit(!is_convertible_v<const G&,E>)expected(const unexpected<G>& error):storage_(unexpect,error.error()),has_(false){}
    template<class G>requires is_constructible_v<E,G>
    constexpr explicit(!is_convertible_v<G,E>)expected(unexpected<G>&& error):storage_(unexpect,std::move(error).error()),has_(false){}
    template<class U,class G>requires(is_void_v<U> && is_constructible_v<E,const G&>)
    constexpr explicit(!is_convertible_v<const G&,E>)expected(const expected<U,G>& other):has_(other.has_value()){
        if(!has_)std::construct_at(std::addressof(storage_.error),other.error());
    }
    template<class U,class G>requires(is_void_v<U> && is_constructible_v<E,G>)
    constexpr explicit(!is_convertible_v<G,E>)expected(expected<U,G>&& other):has_(other.has_value()){
        if(!has_)std::construct_at(std::addressof(storage_.error),std::move(other).error());
    }
    constexpr ~expected()requires is_trivially_destructible_v<E> =default;
    constexpr ~expected()requires(!is_trivially_destructible_v<E>){if(!has_)std::destroy_at(std::addressof(storage_.error));}
    constexpr expected& operator=(const expected&)requires(is_trivially_copy_constructible_v<E> &&
        is_trivially_copy_assignable_v<E> && is_trivially_destructible_v<E>)=default;
    constexpr expected& operator=(const expected& other)requires(is_copy_constructible_v<E> && is_copy_assignable_v<E> &&
        !(is_trivially_copy_constructible_v<E> && is_trivially_copy_assignable_v<E> && is_trivially_destructible_v<E>)){
        if(this!=std::addressof(other)){if(other)emplace();else assign_error(other.error());}return *this;
    }
    constexpr expected& operator=(expected&&)requires(is_trivially_move_constructible_v<E> &&
        is_trivially_move_assignable_v<E> && is_trivially_destructible_v<E>)=default;
    constexpr expected& operator=(expected&& other)noexcept(is_nothrow_move_constructible_v<E> && is_nothrow_move_assignable_v<E>)
        requires(is_move_constructible_v<E> && is_move_assignable_v<E> &&
        !(is_trivially_move_constructible_v<E> && is_trivially_move_assignable_v<E> && is_trivially_destructible_v<E>)){
        if(this!=std::addressof(other)){if(other)emplace();else assign_error(std::move(other).error());}return *this;
    }
    constexpr expected& operator=(const expected&)requires(!is_copy_constructible_v<E> || !is_copy_assignable_v<E>)=delete;
    constexpr expected& operator=(expected&&)requires(!is_move_constructible_v<E> || !is_move_assignable_v<E>)=delete;
    template<class G>requires(is_constructible_v<E,const G&> && is_assignable_v<E&,const G&>)
    constexpr expected& operator=(const unexpected<G>& error){assign_error(error.error());return *this;}
    template<class G>requires(is_constructible_v<E,G> && is_assignable_v<E&,G>)
    constexpr expected& operator=(unexpected<G>&& error){assign_error(std::move(error).error());return *this;}
    constexpr explicit operator bool()const noexcept{return has_;}
    constexpr bool has_value()const noexcept{return has_;}
    constexpr bool has_error()const noexcept{return !has_;}
    constexpr void operator*()const noexcept{need_value();}
    constexpr void value()const{need_value();}
    constexpr E& error()& noexcept{need_error();return storage_.error;}
    constexpr const E& error()const& noexcept{need_error();return storage_.error;}
    constexpr E&& error()&& noexcept{need_error();return std::move(storage_.error);}
    constexpr const E&& error()const&& noexcept{need_error();return std::move(storage_.error);}
    template<class G>constexpr E error_or(G&& other)const& requires(is_copy_constructible_v<E> && is_convertible_v<G,E>){
        return has_?static_cast<E>(std::forward<G>(other)):error();
    }
    template<class G>constexpr E error_or(G&& other)&& requires(is_move_constructible_v<E> && is_convertible_v<G,E>){
        return has_?static_cast<E>(std::forward<G>(other)):std::move(*this).error();
    }
    constexpr void emplace()noexcept{if(!has_){std::destroy_at(std::addressof(storage_.error));storage_.empty=0;has_=true;}}
    constexpr void swap(expected& other)noexcept(is_nothrow_move_constructible_v<E> && is_nothrow_swappable_v<E>)
        requires(is_move_constructible_v<E> && is_swappable_v<E>){
        if(this==std::addressof(other))return;
        if(!has_ && !other.has_){using std::swap;swap(storage_.error,other.storage_.error);}
        else if(has_ && !other.has_){
            std::construct_at(std::addressof(storage_.error),std::move(other.storage_.error));
            other.emplace();has_=false;
        }else if(!has_ && other.has_)other.swap(*this);
    }
    CX_EXPECTED_MONAD(and_then)
    CX_EXPECTED_MONAD(or_else)
    CX_EXPECTED_MONAD(transform)
    CX_EXPECTED_MONAD(transform_error)
};
#undef CX_EXPECTED_MONAD
template<class T,class E,class U,class G>requires(cx::detail::expected::equality<T,U> &&
    requires(const E& e,const G& g){bool(e==g);})
constexpr bool operator==(const expected<T,E>& a,const expected<U,G>& b){
    if(bool(a)!=bool(b))return false;
    if(!a)return a.error()==b.error();
    if constexpr(is_void_v<T>)return true;else return *a==*b;
}
template<class T,class E,class U>requires(!is_void_v<T> && !cx::detail::expected::is_expected<remove_cvref_t<U>> &&
    !cx::detail::expected::is_unexpected<remove_cvref_t<U>> && requires(const T& a,const U& b){bool(a==b);})
constexpr bool operator==(const expected<T,E>& a,const U& b){return a && *a==b;}
template<class T,class E,class G>requires requires(const E& a,const G& b){bool(a==b);}
constexpr bool operator==(const expected<T,E>& a,const unexpected<G>& b){return !a && a.error()==b.error();}
template<class T,class E>constexpr void swap(expected<T,E>& a,expected<T,E>& b)
    noexcept(noexcept(a.swap(b)))requires requires{a.swap(b);}{a.swap(b);}
}
#undef __cpp_lib_expected
#define __cpp_lib_expected 202211L
