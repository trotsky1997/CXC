// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/move_only_function.hpp is the freestanding owning callback"
#endif
#include "function.hpp"
#include <initializer_list>
namespace std{template<class Signature>class move_only_function;}
namespace cx::detail::move_function{
template<class>inline constexpr bool is_wrapper=false;
template<class S>inline constexpr bool is_wrapper<std::move_only_function<S>> = true;
template<class>inline constexpr bool is_tag=false;
template<class T>inline constexpr bool is_tag<std::in_place_type_t<T>> = true;
template<class D,bool Const,int Ref>using target_reference=std::conditional_t<Ref==2,
    std::conditional_t<Const,const D&&,D&&>,std::conditional_t<Const,const D&,D&>>;
template<class R,class D,bool Const,int Ref,bool Noexcept,class... A>inline constexpr bool callable=[]{
    using F=target_reference<D,Const,Ref>;
    if constexpr(!std::is_invocable_r_v<R,F,A...>)return false;
    else if constexpr(Noexcept && !std::is_nothrow_invocable_r_v<R,F,A...>)return false;
    else if constexpr(std::is_reference_v<R> && !std::is_reference_v<std::invoke_result_t<F,A...>>)return false;
    else if constexpr(Ref==0){
        using Other=std::conditional_t<Const,const D&&,D&&>;
        if constexpr(!std::is_invocable_r_v<R,Other,A...>)return false;
        else if constexpr(Noexcept && !std::is_nothrow_invocable_r_v<R,Other,A...>)return false;
        else return !std::is_reference_v<R> || std::is_reference_v<std::invoke_result_t<Other,A...>>;
    }else return true;
}();
template<class R,bool Const,int Ref,bool Noexcept,class... A>class owner{
    struct operations{
        R(*invoke)(void*,A&&...)noexcept(Noexcept);
        void(*destroy)(void*)noexcept;
    };
    void* object_=nullptr;
    const operations* operations_=nullptr;
    template<class D>static R call(void* object,A&&... a)noexcept(Noexcept){
        using F=target_reference<D,Const,Ref>;
        if constexpr(std::is_void_v<R>){std::__invoke(static_cast<F>(*static_cast<D*>(object)),std::forward<A>(a)...);return;}
        else return std::__invoke(static_cast<F>(*static_cast<D*>(object)),std::forward<A>(a)...);
    }
    template<class D>static void destroy(void* object)noexcept{delete static_cast<D*>(object);}
    template<class D>static const operations* table()noexcept{
        static const operations result{&call<D>,&destroy<D>};return &result;
    }
protected:
    owner()noexcept=default;
    owner(std::nullptr_t)noexcept{}
    owner(const owner&)=delete;
    owner& operator=(const owner&)=delete;
    owner(owner&& other)noexcept{take(other);}
    owner& operator=(owner&& other)noexcept{if(this!=std::addressof(other)){clear();take(other);}return *this;}
    template<class F,class D=std::decay_t<F>>requires(!is_tag<D> &&
        std::is_constructible_v<D,F> && callable<R,D,Const,Ref,Noexcept,A...>)
    owner(F&& value){
        if constexpr(std::is_pointer_v<D> || std::is_member_pointer_v<D>){const D probe=value;if(probe==nullptr)return;}
        else if constexpr(is_wrapper<D>)if(!value)return;
        object_=new D(std::forward<F>(value));operations_=table<D>();
    }
    template<class D,class... P>requires(std::is_same_v<D,std::decay_t<D>> &&
        std::is_constructible_v<D,P...> && callable<R,D,Const,Ref,Noexcept,A...>)
    explicit owner(std::in_place_type_t<D>,P&&... p){
        object_=new D(std::forward<P>(p)...);operations_=table<D>();
    }
    template<class D,class U,class... P>requires(std::is_same_v<D,std::decay_t<D>> &&
        std::is_constructible_v<D,std::initializer_list<U>&,P...> && callable<R,D,Const,Ref,Noexcept,A...>)
    explicit owner(std::in_place_type_t<D>,std::initializer_list<U> list,P&&... p){
        object_=new D(list,std::forward<P>(p)...);operations_=table<D>();
    }
    ~owner(){clear();}
    void take(owner& other)noexcept{
        object_=other.object_;operations_=other.operations_;other.object_=nullptr;other.operations_=nullptr;
    }
    void clear()noexcept{
        void* object=object_;const auto* table=operations_;object_=nullptr;operations_=nullptr;
        if(table)table->destroy(object);
    }
    void swap_owner(owner& other)noexcept{
        auto* object=object_;object_=other.object_;other.object_=object;
        const auto* table=operations_;operations_=other.operations_;other.operations_=table;
    }
    bool has_target()const noexcept{return operations_!=nullptr;}
    R invoke(A&&... a)const noexcept(Noexcept){
        if(!operations_)__builtin_trap();
        if constexpr(std::is_void_v<R>){operations_->invoke(object_,std::forward<A>(a)...);return;}
        else return operations_->invoke(object_,std::forward<A>(a)...);
    }
};
}
namespace std{
#define CX_MOVE_FUNCTION(QUALIFIERS,CONSTNESS,REFERENCE,NOEXCEPT) \
template<class R,class... A>class move_only_function<R(A...) QUALIFIERS noexcept(NOEXCEPT)> \
    :private cx::detail::move_function::owner<R,CONSTNESS,REFERENCE,NOEXCEPT,A...>{ \
    using base=cx::detail::move_function::owner<R,CONSTNESS,REFERENCE,NOEXCEPT,A...>; \
public: \
    using result_type=R; \
    move_only_function()noexcept=default; \
    move_only_function(nullptr_t)noexcept:base(nullptr){} \
    move_only_function(const move_only_function&)=delete; \
    move_only_function& operator=(const move_only_function&)=delete; \
    move_only_function(move_only_function&&)noexcept=default; \
    move_only_function& operator=(move_only_function&&)noexcept=default; \
    template<class F,class D=decay_t<F>>requires(!is_same_v<D,move_only_function> && \
        !cx::detail::move_function::is_tag<D> && is_constructible_v<D,F> && \
        cx::detail::move_function::callable<R,D,CONSTNESS,REFERENCE,NOEXCEPT,A...>) \
    move_only_function(F&& value):base(std::forward<F>(value)){} \
    template<class D,class... P>requires(is_same_v<D,decay_t<D>> && is_constructible_v<D,P...> && \
        cx::detail::move_function::callable<R,D,CONSTNESS,REFERENCE,NOEXCEPT,A...>) \
    explicit move_only_function(in_place_type_t<D> tag,P&&... p):base(tag,std::forward<P>(p)...){} \
    template<class D,class U,class... P>requires(is_same_v<D,decay_t<D>> && \
        is_constructible_v<D,initializer_list<U>&,P...> && \
        cx::detail::move_function::callable<R,D,CONSTNESS,REFERENCE,NOEXCEPT,A...>) \
    explicit move_only_function(in_place_type_t<D> tag,initializer_list<U> list,P&&... p) \
        :base(tag,list,std::forward<P>(p)...){} \
    move_only_function& operator=(nullptr_t)noexcept{this->clear();return *this;} \
    template<class F>requires(!is_same_v<decay_t<F>,move_only_function> && \
        is_constructible_v<move_only_function,F>) \
    move_only_function& operator=(F&& value){move_only_function temporary(std::forward<F>(value));swap(temporary);return *this;} \
    explicit operator bool()const noexcept{return this->has_target();} \
    R operator()(A... a) QUALIFIERS noexcept(NOEXCEPT){ \
        if constexpr(is_void_v<R>){this->invoke(std::forward<A>(a)...);return;} \
        else return this->invoke(std::forward<A>(a)...); \
    } \
    void swap(move_only_function& other)noexcept{this->swap_owner(other);} \
    friend bool operator==(const move_only_function& value,nullptr_t)noexcept{return !value;} \
};
CX_MOVE_FUNCTION(,false,0,false)
CX_MOVE_FUNCTION(,false,0,true)
CX_MOVE_FUNCTION(const,true,0,false)
CX_MOVE_FUNCTION(const,true,0,true)
CX_MOVE_FUNCTION(&,false,1,false)
CX_MOVE_FUNCTION(&,false,1,true)
CX_MOVE_FUNCTION(const &,true,1,false)
CX_MOVE_FUNCTION(const &,true,1,true)
CX_MOVE_FUNCTION(&&,false,2,false)
CX_MOVE_FUNCTION(&&,false,2,true)
CX_MOVE_FUNCTION(const &&,true,2,false)
CX_MOVE_FUNCTION(const &&,true,2,true)
#undef CX_MOVE_FUNCTION
template<class Signature>void swap(move_only_function<Signature>& a,move_only_function<Signature>& b)noexcept{a.swap(b);}
}
#undef __cpp_lib_move_only_function
#define __cpp_lib_move_only_function 202110L
