// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/future.hpp requires the freestanding SDK; use <future> when hosted"
#endif
#ifndef _GLIBCXX_FUTURE
#define _GLIBCXX_FUTURE 1
#endif
#include "memory.hpp"
#include "expected.hpp"
#include "condition_variable.hpp"
#include "future_execution.hpp"
#include <functional>
#include <type_traits>
#include <utility>
namespace std{
enum class future_errc{broken_promise=1,future_already_retrieved=2,promise_already_satisfied=3,no_state=4};
enum class future_status{ready,timeout,deferred};
template<class T>class future;
template<class T>class shared_future;
template<class T>class promise;
template<class Signature>class packaged_task;
}
namespace cx::future{
template<class T>using result=std::expected<T,std::future_errc>;
constexpr const char* message(std::future_errc error)noexcept{
    switch(error){
    case std::future_errc::broken_promise:return "promise abandoned before delivery";
    case std::future_errc::future_already_retrieved:return "future already retrieved";
    case std::future_errc::promise_already_satisfied:return "promise already satisfied";
    case std::future_errc::no_state:return "no shared state";
    }
    return "unknown future error";
}
}
namespace cx::detail::future{
template<class T>struct slot{
    union storage{
        unsigned char empty;T value;
        storage()noexcept:empty(0){}
        ~storage(){}
    } data;
    bool constructed=false;
    slot()noexcept=default;
    slot(const slot&)=delete;slot& operator=(const slot&)=delete;
    ~slot(){if(constructed)std::destroy_at(std::addressof(data.value));}
    template<class U>void store(U&& value){
        std::construct_at(std::addressof(data.value),std::forward<U>(value));constructed=true;
    }
    template<class F,class... A>void store_invoked(F&& function,A&&... a){
        // Direct initialization preserves guaranteed elision for an immovable T.
        ::new(const_cast<void*>(static_cast<const volatile void*>(std::addressof(data.value)))) T(std::__invoke(std::forward<F>(function),std::forward<A>(a)...));
        constructed=true;
    }
    T& get()noexcept{if(!constructed)std::terminate();return data.value;}
    const T& get()const noexcept{if(!constructed)std::terminate();return data.value;}
};
template<class T>struct slot<T&>{
    T* pointer=nullptr;
    void store(T& value)noexcept{pointer=std::addressof(value);}
    template<class F,class... A>void store_invoked(F&& function,A&&... a){
        store(std::__invoke(std::forward<F>(function),std::forward<A>(a)...));
    }
    T& get()const noexcept{if(!pointer)std::terminate();return *pointer;}
};
template<class T>requires std::is_void_v<T> struct slot<T>{
    void store()noexcept{}
    template<class F,class... A>void store_invoked(F&& function,A&&... a){
        std::__invoke(std::forward<F>(function),std::forward<A>(a)...);
    }
    void get()const noexcept{}
};
template<class T>struct unique_value{using type=T;};
template<class T>struct unique_value<T&>{using type=std::reference_wrapper<T>;};
template<class T>requires std::is_void_v<T>struct unique_value<T>{using type=void;};
template<class T>struct shared_value{using type=std::reference_wrapper<const T>;};
template<class T>struct shared_value<T&>{using type=std::reference_wrapper<T>;};
template<class T>requires std::is_void_v<T>struct shared_value<T>{using type=void;};
enum class phase{pending,preparing,reserved,ready,broken};
template<class T>class state{
    mutable std::mutex gate_;
    mutable std::condition_variable changed_;
    phase phase_=phase::pending;
    bool retrieved_=false;
    mutable std::move_only_function<void(state&)> deferred_;
    slot<T> value_;
    bool ready()const noexcept{return phase_==phase::ready || phase_==phase::broken;}
    void run_deferred()const{
        std::move_only_function<void(state&)> work;
        {std::lock_guard lock(gate_);work=std::move(deferred_);}
        if(work)work(*const_cast<state*>(this));
    }
    cx::future::result<void> begin_store(bool wait_for_constructor){
        std::unique_lock lock(gate_);
        if(wait_for_constructor)changed_.wait(lock,[this]{return phase_!=phase::preparing;});
        if(phase_!=phase::pending)return std::unexpected(std::future_errc::promise_already_satisfied);
        phase_=phase::preparing;return {};
    }
    void cancel_store()noexcept{
        std::lock_guard lock(gate_);phase_=phase::pending;changed_.notify_all();
    }
public:
    state()noexcept=default;
    state(const state&)=delete;state& operator=(const state&)=delete;
    cx::future::result<void> claim_future(){
        std::lock_guard lock(gate_);
        if(retrieved_)return std::unexpected(std::future_errc::future_already_retrieved);
        retrieved_=true;return {};
    }
    void defer(std::move_only_function<void(state&)> work){
        std::lock_guard lock(gate_);
        if(phase_!=phase::pending || deferred_ || !work)std::terminate();
        deferred_=std::move(work);
    }
    template<class Construct>cx::future::result<void> prepare(bool at_exit,bool wait_for_constructor,Construct&& construct){
        auto available=begin_store(wait_for_constructor);if(!available)return available;
        struct preparation_guard{
            state* owner;bool complete=false;
            ~preparation_guard(){if(!complete)owner->cancel_store();}
        } preparation{this};
        // Keep construction outside the waiting mutex: a long value constructor
        // must not prevent an unrelated future::wait_for from timing out.
        construct(value_);
        {
            std::lock_guard lock(gate_);
            phase_=at_exit?phase::reserved:phase::ready;preparation.complete=true;changed_.notify_all();
        }
        return {};
    }
    template<class... A>cx::future::result<void> store(bool at_exit,A&&... a){
        return prepare(at_exit,true,[&](slot<T>& target){target.store(std::forward<A>(a)...);});
    }
    template<class F,class... A>cx::future::result<void> store_invoked(bool at_exit,F&& function,A&&... a){
        // A second task call fails while the first call is still running.
        return prepare(at_exit,false,[&](slot<T>& target){target.store_invoked(std::forward<F>(function),std::forward<A>(a)...);});
    }
    void abandon()noexcept{
        std::lock_guard lock(gate_);
        if(phase_==phase::pending){phase_=phase::broken;changed_.notify_all();}
    }
    void publish_at_exit()noexcept{
        std::lock_guard lock(gate_);
        if(phase_!=phase::reserved)std::terminate();
        phase_=phase::ready;changed_.notify_all();
    }
    cx::future::result<void> wait_result()const{
        run_deferred();
        std::unique_lock lock(gate_);changed_.wait(lock,[this]{return ready();});
        if(phase_==phase::broken)return std::unexpected(std::future_errc::broken_promise);return {};
    }
    void wait()const{static_cast<void>(wait_result());}
    template<class Rep,class Period>std::future_status wait_for(const std::chrono::duration<Rep,Period>& duration)const{
        std::unique_lock lock(gate_);
        if(deferred_)return std::future_status::deferred;
        return changed_.wait_for(lock,duration,[this]{return ready();})?std::future_status::ready:std::future_status::timeout;
    }
    template<class Clock,class Duration>std::future_status wait_until(const std::chrono::time_point<Clock,Duration>& end)const{
        std::unique_lock lock(gate_);
        if(deferred_)return std::future_status::deferred;
        return changed_.wait_until(lock,end,[this]{return ready();})?std::future_status::ready:std::future_status::timeout;
    }
    slot<T>& value()noexcept{return value_;}
    const slot<T>& value()const noexcept{return value_;}
};
template<class T,class... A>cx::future::result<void> deliver(const std::shared_ptr<state<T>>& value,bool at_exit,A&&... a){
    if(!value)return std::unexpected(std::future_errc::no_state);
    if(!at_exit)return value->store(false,std::forward<A>(a)...);
    using owner=std::shared_ptr<state<T>>;
    auto completion=std::unique_ptr<owner>(new owner(value));
    auto result=value->store(true,std::forward<A>(a)...);
    if(!result)return result;
    cxcabi_after_tls(+[](void* record,void*)noexcept{
        std::unique_ptr<owner> completion(static_cast<owner*>(record));(*completion)->publish_at_exit();
    },completion.release(),nullptr);
    return {};
}
template<class T,class F,class... A>cx::future::result<void> deliver_invoked(const std::shared_ptr<state<T>>& value,bool at_exit,F&& function,A&&... a){
    if(!value)return std::unexpected(std::future_errc::no_state);
    if(!at_exit)return value->store_invoked(false,std::forward<F>(function),std::forward<A>(a)...);
    using owner=std::shared_ptr<state<T>>;
    auto completion=std::unique_ptr<owner>(new owner(value));
    auto result=value->store_invoked(true,std::forward<F>(function),std::forward<A>(a)...);
    if(!result)return result;
    cxcabi_after_tls(+[](void* record,void*)noexcept{
        std::unique_ptr<owner> completion(static_cast<owner*>(record));(*completion)->publish_at_exit();
    },completion.release(),nullptr);
    return {};
}
template<class T>cx::future::result<void> wait_owned(const std::shared_ptr<state<T>>& value,const std::shared_ptr<native_completion>& execution){
    if(execution)execution->wait();
    return value->wait_result();
}
template<class T,class Rep,class Period>std::future_status wait_owned_for(const std::shared_ptr<state<T>>& value,
        const std::shared_ptr<native_completion>& execution,const std::chrono::duration<Rep,Period>& duration){
    if(!execution)return value->wait_for(duration);
    if(!execution->wait_until(cx::detail::timer_for(duration).end))return std::future_status::timeout;
    value->wait();return std::future_status::ready;
}
template<class T,class Clock,class Duration>std::future_status wait_owned_until(const std::shared_ptr<state<T>>& value,
        const std::shared_ptr<native_completion>& execution,const std::chrono::time_point<Clock,Duration>& end){
    if(!execution)return value->wait_until(end);
    for(;;){
        const auto timer=cx::detail::timer_until(end,Clock::now());
        if(execution->wait_until(timer.end)){value->wait();return std::future_status::ready;}
        if(cx::detail::deadline_reached(end,Clock::now()))return std::future_status::timeout;
    }
}
}
namespace std{
template<class T>class future{
    static_assert(is_void_v<T> || is_lvalue_reference_v<T> || (is_object_v<T> && !is_array_v<T> && is_destructible_v<T>));
    using state=cx::detail::future::state<T>;
    using completion=cx::detail::future::native_completion;
    shared_ptr<state> state_;
    // Destroy the external execution owner before releasing our result state.
    shared_ptr<completion> execution_;
    friend class promise<T>;friend class shared_future<T>;
    friend struct cx::detail::future::async_access;
    explicit future(shared_ptr<state> value,shared_ptr<completion> execution={})noexcept
        :state_(std::move(value)),execution_(std::move(execution)){}
    shared_ptr<state> require()const{if(!state_)terminate();return state_;}
public:
    future()noexcept=default;
    future(const future&)=delete;future& operator=(const future&)=delete;
    future(future&&)noexcept=default;future& operator=(future&&)noexcept=default;
    bool valid()const noexcept{return bool(state_);}
    void wait()const{static_cast<void>(cx::detail::future::wait_owned(require(),execution_));}
    template<class Rep,class Period>future_status wait_for(const chrono::duration<Rep,Period>& duration)const{
        return cx::detail::future::wait_owned_for(require(),execution_,duration);
    }
    template<class Clock,class Duration>future_status wait_until(const chrono::time_point<Clock,Duration>& end)const{
        return cx::detail::future::wait_owned_until(require(),execution_,end);
    }
    decltype(auto) get(){
        auto value=std::move(state_);auto execution=std::move(execution_);if(!value)terminate();
        auto result=cx::detail::future::wait_owned(value,execution);if(!result)terminate();
        if constexpr(is_void_v<T>)return;
        else if constexpr(is_lvalue_reference_v<T>)return value->value().get();
        else return T(std::move(value->value().get()));
    }
    cx::future::result<typename cx::detail::future::unique_value<T>::type> try_get(){
        auto value=std::move(state_);auto execution=std::move(execution_);
        if(!value)return unexpected(future_errc::no_state);
        auto result=cx::detail::future::wait_owned(value,execution);if(!result)return unexpected(result.error());
        using R=cx::future::result<typename cx::detail::future::unique_value<T>::type>;
        if constexpr(is_void_v<T>)return R{};
        else if constexpr(is_lvalue_reference_v<T>)return R(in_place,std::ref(value->value().get()));
        else return R(in_place,std::move(value->value().get()));
    }
    shared_future<T> share()noexcept;
};
template<class T>class shared_future{
    static_assert(is_void_v<T> || is_lvalue_reference_v<T> || (is_object_v<T> && !is_array_v<T> && is_destructible_v<T>));
    using state=cx::detail::future::state<T>;
    shared_ptr<state> state_;
    shared_ptr<cx::detail::future::native_completion> execution_;
    shared_ptr<state> require()const{if(!state_)terminate();return state_;}
public:
    shared_future()noexcept=default;
    shared_future(future<T>&& other)noexcept:state_(std::move(other.state_)),execution_(std::move(other.execution_)){}
    shared_future(const shared_future&)noexcept=default;shared_future& operator=(const shared_future&)noexcept=default;
    shared_future(shared_future&&)noexcept=default;shared_future& operator=(shared_future&&)noexcept=default;
    bool valid()const noexcept{return bool(state_);}
    void wait()const{static_cast<void>(cx::detail::future::wait_owned(require(),execution_));}
    template<class Rep,class Period>future_status wait_for(const chrono::duration<Rep,Period>& duration)const{
        return cx::detail::future::wait_owned_for(require(),execution_,duration);
    }
    template<class Clock,class Duration>future_status wait_until(const chrono::time_point<Clock,Duration>& end)const{
        return cx::detail::future::wait_owned_until(require(),execution_,end);
    }
    decltype(auto) get()const{
        auto value=require();auto result=cx::detail::future::wait_owned(value,execution_);if(!result)terminate();
        if constexpr(is_void_v<T>)return;
        else if constexpr(is_lvalue_reference_v<T>)return value->value().get();
        else return static_cast<const T&>(value->value().get());
    }
    cx::future::result<typename cx::detail::future::shared_value<T>::type> try_get()const{
        auto value=state_;if(!value)return unexpected(future_errc::no_state);
        auto result=cx::detail::future::wait_owned(value,execution_);if(!result)return unexpected(result.error());
        using R=cx::future::result<typename cx::detail::future::shared_value<T>::type>;
        if constexpr(is_void_v<T>)return R{};
        else if constexpr(is_lvalue_reference_v<T>)return R(in_place,std::ref(value->value().get()));
        else return R(in_place,std::cref(value->value().get()));
    }
};
template<class T>shared_future<T> future<T>::share()noexcept{return shared_future<T>(std::move(*this));}
template<class T>class promise{
    template<class Signature>friend class packaged_task;
    static_assert(is_void_v<T> || is_lvalue_reference_v<T> || (is_object_v<T> && !is_array_v<T> && is_destructible_v<T>));
    using state=cx::detail::future::state<T>;
    shared_ptr<state> state_;
    static void require_success(const cx::future::result<void>& value){if(!value)terminate();}
    void abandon()noexcept{if(state_)state_->abandon();}
public:
    promise():state_(make_shared<state>()){}
    promise(const promise&)=delete;promise& operator=(const promise&)=delete;
    promise(promise&&)noexcept=default;
    promise& operator=(promise&& other)noexcept{
        if(this!=std::addressof(other)){abandon();state_=std::move(other.state_);}return *this;
    }
    ~promise(){abandon();}
    void swap(promise& other)noexcept{state_.swap(other.state_);}
    cx::future::result<future<T>> try_get_future(){
        if(!state_)return unexpected(future_errc::no_state);
        auto result=state_->claim_future();if(!result)return unexpected(result.error());
        return future<T>(state_);
    }
    future<T> get_future(){
        auto result=try_get_future();if(!result)terminate();return std::move(*result);
    }
#define CX_PROMISE_VALUE_METHODS(STDNAME,TRYNAME,DEFERRED) \
    template<class U=T>requires(is_same_v<U,T> && !is_void_v<U> && !is_reference_v<U> && is_copy_constructible_v<U>) \
    cx::future::result<void> TRYNAME(const type_identity_t<U>& value){return cx::detail::future::deliver(state_,DEFERRED,value);} \
    template<class U=T>requires(is_same_v<U,T> && !is_void_v<U> && !is_reference_v<U> && is_move_constructible_v<U>) \
    cx::future::result<void> TRYNAME(type_identity_t<U>&& value){return cx::detail::future::deliver(state_,DEFERRED,std::move(value));} \
    template<class U=T>requires(is_same_v<U,T> && is_lvalue_reference_v<U>) \
    cx::future::result<void> TRYNAME(remove_reference_t<U>& value){return cx::detail::future::deliver(state_,DEFERRED,value);} \
    template<class U=T>requires(is_same_v<U,T> && is_void_v<U>) \
    cx::future::result<void> TRYNAME(){return cx::detail::future::deliver(state_,DEFERRED);} \
    template<class U=T>requires(is_same_v<U,T> && !is_void_v<U> && !is_reference_v<U> && is_copy_constructible_v<U>) \
    void STDNAME(const type_identity_t<U>& value){require_success(TRYNAME(value));} \
    template<class U=T>requires(is_same_v<U,T> && !is_void_v<U> && !is_reference_v<U> && is_move_constructible_v<U>) \
    void STDNAME(type_identity_t<U>&& value){require_success(TRYNAME(std::move(value)));} \
    template<class U=T>requires(is_same_v<U,T> && is_lvalue_reference_v<U>) \
    void STDNAME(remove_reference_t<U>& value){require_success(TRYNAME(value));} \
    template<class U=T>requires(is_same_v<U,T> && is_void_v<U>) \
    void STDNAME(){require_success(TRYNAME());}
    CX_PROMISE_VALUE_METHODS(set_value,try_set_value,false)
    CX_PROMISE_VALUE_METHODS(set_value_at_thread_exit,try_set_value_at_thread_exit,true)
#undef CX_PROMISE_VALUE_METHODS
    // Cross-thread arbitrary exception transport is not supplied by this SDK.
    template<class Exception>void set_exception(Exception&&)=delete;
    template<class Exception>void set_exception_at_thread_exit(Exception&&)=delete;
};
template<class T>void swap(promise<T>& a,promise<T>& b)noexcept{a.swap(b);}
}

#include "packaged_task.hpp"

#include "std_async.hpp"
