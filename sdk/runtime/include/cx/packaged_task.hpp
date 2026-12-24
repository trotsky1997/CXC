// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/packaged_task.hpp requires the freestanding SDK; use <future> when hosted"
#endif
#include "future.hpp"
#include "move_only_function.hpp"
namespace std{
template<class R,class... A>class packaged_task<R(A...)>{
    // Reference arguments avoid an additional value-argument hop in the erased call.
    using callback=move_only_function<R(A&&...) &>;
    template<class D>struct owned_callable{
        D function;
        template<class F>explicit owned_callable(void*& address,F&& value)
            :function(std::forward<F>(value)){address=std::addressof(function);}
        R operator()(A&&... a)&{
            if constexpr(is_void_v<R>){std::__invoke(function,std::forward<A>(a)...);return;}
            else return std::__invoke(function,std::forward<A>(a)...);
        }
    };
    template<class D>static callback relocate(void*& address,void* previous){
        return callback(in_place_type<owned_callable<D>>,address,std::move(*static_cast<D*>(previous)));
    }
    void* target_=nullptr;
    callback(*relocate_)(void*&,void*)=nullptr;
    callback callable_;
    unique_ptr<promise<R>> producer_;
    static void require_success(const cx::future::result<void>& value){if(!value)terminate();}
    cx::future::result<void> execute(bool at_exit,A&&... a)noexcept{
        if(!producer_)return unexpected(future_errc::no_state);
        // This profile has no exception_ptr transport. A target/result exception
        // terminates here instead of leaving a consumed task permanently pending.
#if defined(__cpp_exceptions)
        try{
#endif
            return cx::detail::future::deliver_invoked(producer_->state_,at_exit,callable_,std::forward<A>(a)...);
#if defined(__cpp_exceptions)
        }catch(...){terminate();}
#endif
    }
public:
    packaged_task()noexcept=default;
    template<class F,class D=decay_t<F>>requires(!is_same_v<D,packaged_task> &&
        is_constructible_v<D,F> && is_move_constructible_v<D> &&
        cx::detail::move_function::callable<R,D,false,1,false,A&&...>)
    explicit packaged_task(F&& function)
        :relocate_(&relocate<D>),callable_(in_place_type<owned_callable<D>>,target_,std::forward<F>(function)),
         producer_(new promise<R>()){}
    packaged_task(const packaged_task&)=delete;
    packaged_task& operator=(const packaged_task&)=delete;
    packaged_task(packaged_task&& other)noexcept
        :target_(std::exchange(other.target_,nullptr)),relocate_(std::exchange(other.relocate_,nullptr)),
         callable_(std::move(other.callable_)),producer_(std::move(other.producer_)){}
    packaged_task& operator=(packaged_task&& other)noexcept{
        if(this!=std::addressof(other)){packaged_task temporary(std::move(other));swap(temporary);}return *this;
    }
    ~packaged_task()=default;
    void swap(packaged_task& other)noexcept{
        std::swap(target_,other.target_);std::swap(relocate_,other.relocate_);
        callable_.swap(other.callable_);producer_.swap(other.producer_);
    }
    bool valid()const noexcept{return bool(producer_);}
    cx::future::result<future<R>> try_get_future(){
        if(!producer_)return unexpected(future_errc::no_state);return producer_->try_get_future();
    }
    future<R> get_future(){
        auto result=try_get_future();if(!result)terminate();return std::move(*result);
    }
    void operator()(A... a){require_success(execute(false,std::forward<A>(a)...));}
    cx::future::result<void> try_invoke(A... a){return execute(false,std::forward<A>(a)...);}
    void make_ready_at_thread_exit(A... a){require_success(execute(true,std::forward<A>(a)...));}
    cx::future::result<void> try_make_ready_at_thread_exit(A... a){return execute(true,std::forward<A>(a)...);}
    cx::future::result<void> try_reset(){
        if(!producer_)return unexpected(future_errc::no_state);
        // Construct replacements before abandoning the old shared state. The
        // actual stored callable is move-constructed, rather than cloned/reset.
        auto replacement=unique_ptr<promise<R>>(new promise<R>());
        void* address=nullptr;
        callback renewed=relocate_(address,target_);
        callable_.swap(renewed);target_=address;producer_.swap(replacement);
        return {};
    }
    void reset(){require_success(try_reset());}
};
template<class R,class... A>packaged_task(R(*)(A...))->packaged_task<R(A...)>;
template<class R,class... A>packaged_task(R(*)(A...)noexcept)->packaged_task<R(A...)>;
template<class F>packaged_task(F)->packaged_task<typename cx::detail::function::signature<decltype(&F::operator())>::type>;
template<class R,class... A>void swap(packaged_task<R(A...)>& left,packaged_task<R(A...)>& right)noexcept{left.swap(right);}
}
