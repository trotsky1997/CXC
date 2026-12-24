// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/function.hpp is the freestanding owning callback; use <functional> when hosted"
#endif
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>
#include <bits/invoke.h>
#include <bits/refwrap.h>
#if defined(__cpp_rtti)
#include <typeinfo>
#endif
namespace std{template<class Signature>class function;}
namespace cx::detail::function{
template<class T>inline constexpr unsigned char type_token=0;
template<class>inline constexpr bool is_function=false;
template<class S>inline constexpr bool is_function<std::function<S>> = true;
template<class R,class F,class... A>inline constexpr bool compatible=[]{
    if constexpr(!std::is_invocable_r_v<R,F&,A...>)return false;
    else if constexpr(std::is_reference_v<R>)
        return std::is_reference_v<std::invoke_result_t<F&,A...>>;
    else return true;
}();
template<class>struct signature;
#define CX_FUNCTION_SIGNATURE(qualifiers) \
    template<class R,class C,class... A>struct signature<R(C::*)(A...) qualifiers>{using type=R(A...);};
CX_FUNCTION_SIGNATURE()
CX_FUNCTION_SIGNATURE(const)
CX_FUNCTION_SIGNATURE(noexcept)
CX_FUNCTION_SIGNATURE(const noexcept)
CX_FUNCTION_SIGNATURE(&)
CX_FUNCTION_SIGNATURE(const &)
CX_FUNCTION_SIGNATURE(& noexcept)
CX_FUNCTION_SIGNATURE(const & noexcept)
CX_FUNCTION_SIGNATURE(&&)
CX_FUNCTION_SIGNATURE(const &&)
CX_FUNCTION_SIGNATURE(&& noexcept)
CX_FUNCTION_SIGNATURE(const && noexcept)
#undef CX_FUNCTION_SIGNATURE
}
namespace std{
template<class R,class... A>class function<R(A...)>{
    struct operations{
        R(*invoke)(void*,A&&...);
        void*(*clone)(const void*);
        void(*destroy)(void*)noexcept;
        const void* token;
#if defined(__cpp_rtti)
        const type_info&(*type)()noexcept;
#endif
    };
    void* object_=nullptr;
    const operations* operations_=nullptr;
    template<class F>static R call(void* object,A&&... a){
        if constexpr(is_void_v<R>){std::__invoke(*static_cast<F*>(object),std::forward<A>(a)...);return;}
        else return std::__invoke(*static_cast<F*>(object),std::forward<A>(a)...);
    }
    template<class F>static void* copy_object(const void* object){return new F(*static_cast<const F*>(object));}
    template<class F>static void delete_object(void* object)noexcept{delete static_cast<F*>(object);}
#if defined(__cpp_rtti)
    template<class F>static const type_info& object_type()noexcept{return typeid(F);}
#endif
    template<class F>static const operations* table()noexcept{
        static const operations value{
            &call<F>,&copy_object<F>,&delete_object<F>,&cx::detail::function::type_token<F>
#if defined(__cpp_rtti)
            ,&object_type<F>
#endif
        };
        return &value;
    }
    void clear()noexcept{
        auto* object=object_;auto* table=operations_;
        object_=nullptr;operations_=nullptr;
        if(table)table->destroy(object);
    }
    void take(function& other)noexcept{
        object_=other.object_;operations_=other.operations_;
        other.object_=nullptr;other.operations_=nullptr;
    }
public:
    using result_type=R;
    function()noexcept=default;
    function(nullptr_t)noexcept{}
    function(const function& other){
        if(other.operations_){object_=other.operations_->clone(other.object_);operations_=other.operations_;}
    }
    function(function&& other)noexcept{take(other);}
    template<class F,class D=decay_t<F>>
        requires(!is_same_v<D,function> && is_copy_constructible_v<D> &&
                 is_constructible_v<D,F> && cx::detail::function::compatible<R,D,A...>)
    function(F&& target){
        if constexpr(is_pointer_v<D> || is_member_pointer_v<D>){const D probe=target;if(probe==nullptr)return;}
        else if constexpr(cx::detail::function::is_function<D>)if(!target)return;
        object_=new D(std::forward<F>(target));operations_=table<D>();
    }
    ~function(){clear();}
    function& operator=(const function& other){
        if(this!=std::addressof(other)){function temporary(other);swap(temporary);}return *this;
    }
    function& operator=(function&& other)noexcept{
        if(this!=std::addressof(other)){clear();take(other);}return *this;
    }
    function& operator=(nullptr_t)noexcept{clear();return *this;}
    template<class F>requires(!is_same_v<decay_t<F>,function> && requires(F&& target){function(std::forward<F>(target));})
    function& operator=(F&& target){function temporary(std::forward<F>(target));swap(temporary);return *this;}
    void swap(function& other)noexcept{
        auto* object=object_;object_=other.object_;other.object_=object;
        auto* table=operations_;operations_=other.operations_;other.operations_=table;
    }
    explicit operator bool()const noexcept{return operations_!=nullptr;}
    R operator()(A... a)const{
        // This profile does not throw bad_function_call.
        if(!operations_)__builtin_trap();
        if constexpr(is_void_v<R>){operations_->invoke(object_,std::forward<A>(a)...);return;}
        else return operations_->invoke(object_,std::forward<A>(a)...);
    }
    template<class T>T* target()noexcept{
        if constexpr(!is_object_v<T>)return nullptr;
        else return operations_ && operations_->token==&cx::detail::function::type_token<remove_cv_t<T>>
            ?static_cast<T*>(object_):nullptr;
    }
    template<class T>const T* target()const noexcept{
        if constexpr(!is_object_v<T>)return nullptr;
        else return operations_ && operations_->token==&cx::detail::function::type_token<remove_cv_t<T>>
            ?static_cast<const T*>(object_):nullptr;
    }
#if defined(__cpp_rtti)
    const type_info& target_type()const noexcept{return operations_?operations_->type():typeid(void);}
#endif
};
template<class R,class... A>function(R(*)(A...))->function<R(A...)>;
template<class R,class... A>function(R(*)(A...)noexcept)->function<R(A...)>;
template<class F>function(F)->function<typename cx::detail::function::signature<decltype(&F::operator())>::type>;
template<class R,class... A>void swap(function<R(A...)>& a,function<R(A...)>& b)noexcept{a.swap(b);}
template<class R,class... A>bool operator==(const function<R(A...)>& value,nullptr_t)noexcept{return !value;}
}
