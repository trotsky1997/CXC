// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/jthread.hpp requires the freestanding SDK; use <thread> when hosted"
#endif
#ifdef CX_NATIVE_SELECTED_JTHREAD
#include <stop_token>
#else
#include "thread.hpp"
#include "stop_token.hpp"
#endif
namespace std{
class jthread{
    stop_source source_;
    thread worker_;
    template<class F,class... A>static thread start(stop_token token,F&& function,A&&... a){
#ifdef CX_NATIVE_SELECTED_JTHREAD
        if constexpr(requires { cx::rt::declval<decay_t<F>>()(cx::rt::declval<stop_token>(),cx::rt::declval<decay_t<A>>()...); })
#else
        if constexpr(is_invocable_v<decay_t<F>,stop_token,decay_t<A>...>)
#endif
            return thread(std::forward<F>(function),std::move(token),std::forward<A>(a)...);
        else return thread(std::forward<F>(function),std::forward<A>(a)...);
    }
public:
    using id=thread::id;
#ifndef CX_NATIVE_SELECTED_JTHREAD
    using native_handle_type=thread::native_handle_type;
#endif
    jthread()noexcept:source_(nostopstate){}
#ifdef CX_NATIVE_SELECTED_JTHREAD
    template<class F,class... A>requires(!is_same_v<remove_cvref_t<F>,jthread> &&
        is_constructible<decay_t<F>,F>::value && (is_constructible<decay_t<A>,A>::value && ...) &&
        (requires { cx::rt::declval<decay_t<F>>()(cx::rt::declval<stop_token>(),cx::rt::declval<decay_t<A>>()...); } ||
         requires { cx::rt::declval<decay_t<F>>()(cx::rt::declval<decay_t<A>>()...); }))
#else
    template<class F,class... A>requires(!is_same_v<remove_cvref_t<F>,jthread> &&
        is_constructible_v<decay_t<F>,F> && (is_constructible_v<decay_t<A>,A> && ...) &&
        (is_invocable_v<decay_t<F>,stop_token,decay_t<A>...> || is_invocable_v<decay_t<F>,decay_t<A>...>))
#endif
    explicit jthread(F&& function,A&&... a)
        :source_(),worker_(start(source_.get_token(),std::forward<F>(function),std::forward<A>(a)...)){}
    jthread(const jthread&)=delete;jthread& operator=(const jthread&)=delete;
    jthread(jthread&&)noexcept=default;
    jthread& operator=(jthread&& other)noexcept{
        if(this!=&other){
            if(joinable()){request_stop();join();}
            source_=std::move(other.source_);worker_=std::move(other.worker_);
        }
        return *this;
    }
    ~jthread(){if(joinable()){request_stop();join();}}
    void swap(jthread& other)noexcept{source_.swap(other.source_);worker_.swap(other.worker_);}
    bool joinable()const noexcept{return worker_.joinable();}
    void join(){worker_.join();}
    id get_id()const noexcept{return worker_.get_id();}
#ifndef CX_NATIVE_SELECTED_JTHREAD
    void detach(){worker_.detach();}
    native_handle_type native_handle(){return worker_.native_handle();}
#endif
    stop_source get_stop_source()noexcept{return source_;}
    stop_token get_stop_token()const noexcept{return source_.get_token();}
    bool request_stop()noexcept{return source_.request_stop();}
    static unsigned hardware_concurrency()noexcept{return thread::hardware_concurrency();}
};
inline void swap(jthread& left,jthread& right)noexcept{left.swap(right);}
}
#undef __cpp_lib_jthread
#define __cpp_lib_jthread 201911L
