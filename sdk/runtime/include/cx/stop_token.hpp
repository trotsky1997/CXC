// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/stop_token.hpp requires the freestanding SDK; use <stop_token> when hosted"
#endif
#ifndef _GLIBCXX_STOP_TOKEN
#define _GLIBCXX_STOP_TOKEN 1
#endif
#ifdef CX_NATIVE_SELECTED_STOP_TOKEN
#include <memory>
#include <mutex>
#include <cx/native_worker.hpp>
#include <cx/condition_state.hpp>
#else
#include "memory.hpp"
#include "mutex.hpp"
#include "condition_state.hpp"
#endif
#include <limits>
#include <type_traits>
#include <utility>
namespace cx::detail::stop{
[[noreturn]] inline void fail_stop() noexcept {
#ifdef CX_NATIVE_SELECTED_STOP_TOKEN
    __builtin_trap();
#else
    std::terminate();
#endif
}
struct callback_node{
    callback_node* previous=nullptr;
    callback_node* next=nullptr;
    void(*invoke)(callback_node*)noexcept=nullptr;
    bool linked=false;
    bool executing=false;
    unsigned executor=0;
    bool* destroyed=nullptr;
};
class state{
    std::mutex gate_;
    cx::detail::wait_queue completed_;
    callback_node* first_=nullptr;
    alignas(unsigned) unsigned requested_=0;
    alignas(std::size_t) std::size_t sources_=1;
    void unlink(callback_node& node)noexcept{
        if(node.previous)node.previous->next=node.next;else first_=node.next;
        if(node.next)node.next->previous=node.previous;
        node.previous=nullptr;node.next=nullptr;node.linked=false;
    }
    void wait_once(std::unique_lock<std::mutex>& lock)noexcept{
        cx::detail::wait_node pending;
        if(!cx::detail::enqueue(completed_,pending,&gate_))fail_stop();
        lock.unlock();cx::detail::park(pending,{});lock.lock();
    }
public:
    state()noexcept=default;
    state(const state&)=delete;state& operator=(const state&)=delete;
    void add_source()noexcept{
        if(__atomic_fetch_add(&sources_,std::size_t(1),__ATOMIC_RELAXED)==std::numeric_limits<std::size_t>::max())fail_stop();
    }
    void remove_source()noexcept{
        if(!__atomic_fetch_sub(&sources_,std::size_t(1),__ATOMIC_ACQ_REL))fail_stop();
    }
    bool requested()const noexcept{return __atomic_load_n(&requested_,__ATOMIC_ACQUIRE)!=0;}
    bool possible()const noexcept{
        // The final source release may follow publication inside a callback.
        return __atomic_load_n(&sources_,__ATOMIC_ACQUIRE)!=0 || requested();
    }
    bool attach(callback_node& node)noexcept{
        std::unique_lock<std::mutex> lock(gate_);
        if(requested()){
            auto invoke=node.invoke;lock.unlock();invoke(&node);return false;
        }
        if(!__atomic_load_n(&sources_,__ATOMIC_ACQUIRE))return false;
        node.next=first_;if(first_)first_->previous=&node;
        first_=&node;node.linked=true;return true;
    }
    void detach(callback_node& node)noexcept{
        std::unique_lock<std::mutex> lock(gate_);
        if(node.linked)unlink(node);
        if(!node.executing)return;
        if(node.executor==cxcrt_thread_id()){
            // An executing callback may destroy its own registration.
            *node.destroyed=true;return;
        }
        while(node.executing)wait_once(lock);
    }
    bool request()noexcept{
        std::unique_lock<std::mutex> lock(gate_);
        if(requested())return false;
        __atomic_store_n(&requested_,1u,__ATOMIC_RELEASE);
        while(first_){
            auto* node=first_;unlink(*node);
            bool destroyed=false;
            node->executing=true;node->executor=cxcrt_thread_id();node->destroyed=&destroyed;
            auto invoke=node->invoke;
            lock.unlock();invoke(node);lock.lock();
            if(!destroyed){
                node->executing=false;node->executor=0;node->destroyed=nullptr;
                cx::detail::notify(completed_,true);
            }
        }
        return true;
    }
};
}
namespace std{
template<class Callback>class stop_callback;
class stop_source;
struct nostopstate_t{explicit constexpr nostopstate_t()=default;};
inline constexpr nostopstate_t nostopstate{};
class stop_token{
    shared_ptr<cx::detail::stop::state> state_;
    explicit stop_token(shared_ptr<cx::detail::stop::state> value)noexcept:state_(std::move(value)){}
    friend class stop_source;
    template<class Callback>friend class stop_callback;
public:
    template<class Callback>using callback_type=stop_callback<Callback>;
    stop_token()noexcept=default;
    stop_token(const stop_token&)noexcept=default;stop_token(stop_token&&)noexcept=default;
    stop_token& operator=(const stop_token&)noexcept=default;stop_token& operator=(stop_token&&)noexcept=default;
    void swap(stop_token& other)noexcept{state_.swap(other.state_);}
    bool stop_requested()const noexcept{return state_ && state_->requested();}
    bool stop_possible()const noexcept{return state_ && state_->possible();}
    friend bool operator==(const stop_token& left,const stop_token& right)noexcept{return left.state_.get()==right.state_.get();}
};
inline void swap(stop_token& left,stop_token& right)noexcept{left.swap(right);}
class stop_source{
    shared_ptr<cx::detail::stop::state> state_;
public:
    stop_source():state_(make_shared<cx::detail::stop::state>()){}
    explicit stop_source(nostopstate_t)noexcept{}
    stop_source(const stop_source& other)noexcept:state_(other.state_){if(state_)state_->add_source();}
    stop_source(stop_source&&)noexcept=default;
    stop_source& operator=(const stop_source& other)noexcept{
        if(this!=&other){stop_source copy(other);swap(copy);}return *this;
    }
    stop_source& operator=(stop_source&& other)noexcept{
        if(this!=&other){stop_source moved(std::move(other));swap(moved);}return *this;
    }
    ~stop_source(){if(state_)state_->remove_source();}
    void swap(stop_source& other)noexcept{state_.swap(other.state_);}
    stop_token get_token()const noexcept{return state_?stop_token(state_):stop_token();}
    bool stop_possible()const noexcept{return bool(state_);}
    bool stop_requested()const noexcept{return state_ && state_->requested();}
    bool request_stop()noexcept{auto value=state_;return value && value->request();}
    friend bool operator==(const stop_source& left,const stop_source& right)noexcept{return left.state_.get()==right.state_.get();}
};
inline void swap(stop_source& left,stop_source& right)noexcept{left.swap(right);}
template<class Callback>class stop_callback:private cx::detail::stop::callback_node{
#ifdef CX_NATIVE_SELECTED_STOP_TOKEN
    static_assert(requires(Callback&& cb){std::forward<Callback>(cb)();} &&
                  is_nothrow_destructible_v<Callback>,
#else
    static_assert(is_invocable_v<Callback> && is_nothrow_destructible_v<Callback>,
#endif
                  "a stop callback must be invocable and nothrow destructible");
    Callback callback_;
    shared_ptr<cx::detail::stop::state> state_;
    static void run(cx::detail::stop::callback_node* node)noexcept{
        auto* self=static_cast<stop_callback*>(node);
#if defined(__cpp_exceptions)
        try{
#endif
#ifdef CX_NATIVE_SELECTED_STOP_TOKEN
            std::forward<Callback>(self->callback_)();
#else
            std::__invoke(std::forward<Callback>(self->callback_));
#endif
#if defined(__cpp_exceptions)
        }catch(...){cx::detail::stop::fail_stop();}
#endif
    }
    void attach()noexcept{
        this->invoke=&run;
        if(state_ && !state_->attach(*this))state_.reset();
    }
public:
    using callback_type=Callback;
    template<class Initializer>requires (is_constructible<Callback,Initializer>::value)
    explicit stop_callback(const stop_token& token,Initializer&& value)noexcept(is_nothrow_constructible_v<Callback,Initializer>)
        :callback_(std::forward<Initializer>(value)),state_(token.state_){attach();}
    template<class Initializer>requires (is_constructible<Callback,Initializer>::value)
    explicit stop_callback(stop_token&& token,Initializer&& value)noexcept(is_nothrow_constructible_v<Callback,Initializer>)
        :callback_(std::forward<Initializer>(value)),state_(std::move(token.state_)){attach();}
    ~stop_callback(){if(state_)state_->detach(*this);}
    stop_callback(const stop_callback&)=delete;stop_callback(stop_callback&&)=delete;
    stop_callback& operator=(const stop_callback&)=delete;stop_callback& operator=(stop_callback&&)=delete;
};
template<class Callback>stop_callback(stop_token,Callback)->stop_callback<Callback>;
}
#undef __cpp_lib_jthread
#define __cpp_lib_jthread 201911L
