// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/std_async.hpp requires the freestanding SDK; use <future> when hosted"
#endif
#include "future.hpp"
#include <tuple>
namespace std{
enum class launch:unsigned{async=1,deferred=2};
constexpr launch operator|(launch left,launch right)noexcept{return launch(unsigned(left)|unsigned(right));}
constexpr launch operator&(launch left,launch right)noexcept{return launch(unsigned(left)&unsigned(right));}
constexpr launch operator^(launch left,launch right)noexcept{return launch(unsigned(left)^unsigned(right));}
constexpr launch operator~(launch value)noexcept{return launch(~unsigned(value));}
constexpr launch& operator|=(launch& left,launch right)noexcept{return left=left|right;}
constexpr launch& operator&=(launch& left,launch right)noexcept{return left=left&right;}
constexpr launch& operator^=(launch& left,launch right)noexcept{return left=left^right;}
}
namespace cx::future{
enum class launch_errc{invalid_policy,resource_unavailable};
template<class T>using launch_result=std::expected<std::future<T>,launch_errc>;
constexpr const char* message(launch_errc error)noexcept{
    switch(error){
    case launch_errc::invalid_policy:return "invalid async launch policy";
    case launch_errc::resource_unavailable:return "native async worker unavailable";
    }
    return "unknown async launch error";
}
}
namespace cx::detail::future{
struct async_access{
    template<class T>static std::future<T> make(std::shared_ptr<state<T>> value,
                                              std::shared_ptr<native_completion> execution={}){
        auto claimed=value->claim_future();if(!claimed)std::terminate();
        return std::future<T>(std::move(value),std::move(execution));
    }
};
template<class F,class... A>inline constexpr bool async_arguments=
    std::is_constructible_v<std::decay_t<F>,F> &&
    (std::is_constructible_v<std::decay_t<A>,A> && ...) &&
    std::is_invocable_v<std::decay_t<F>,std::decay_t<A>...>;
template<class F,class... A>struct invocation{
    std::tuple<F,A...> values;
    template<class Fn,class... P>explicit invocation(Fn&& function,P&&... a)
        :values(std::forward<Fn>(function),std::forward<P>(a)...){}
};
template<class R,class Work>void invoke_work(state<R>& target,Work& work)noexcept{
#if defined(__cpp_exceptions)
    try{
#endif
        std::apply([&](auto& function,auto&... a){
            auto delivered=target.store_invoked(false,std::move(function),std::move(a)...);
            if(!delivered)std::terminate();
        },work.values);
#if defined(__cpp_exceptions)
    }catch(...){std::terminate();}
#endif
}
template<class R,class Work>struct native_call{
    std::shared_ptr<state<R>> result;
    std::unique_ptr<Work> work;
    static void run(void* raw)noexcept{
        std::unique_ptr<native_call> call(static_cast<native_call*>(raw));
        invoke_work(*call->result,*call->work);
    }
};
using native_launcher=void*(*)(void(*)(void*),void*,__SIZE_TYPE__)noexcept;
template<class F,class... A>requires async_arguments<F,A...>
auto launch_task_on(native_launcher start_worker,std::launch policy,F&& function,A&&... a)
    ->cx::future::launch_result<std::invoke_result_t<std::decay_t<F>,std::decay_t<A>...>>{
    using R=std::invoke_result_t<std::decay_t<F>,std::decay_t<A>...>;
    using Work=invocation<std::decay_t<F>,std::decay_t<A>...>;
    const auto bits=unsigned(policy);
    if(!bits || (bits&~3u))return std::unexpected(cx::future::launch_errc::invalid_policy);
    auto value=std::make_shared<state<R>>();
    // Materialize every decayed value in the caller before a worker can run.
    auto work=std::unique_ptr<Work>(new Work(std::forward<F>(function),std::forward<A>(a)...));
    if(bits&unsigned(std::launch::async)){
        auto execution=std::make_shared<native_completion>();
        auto call=std::unique_ptr<native_call<R,Work>>(new native_call<R,Work>{value,std::move(work)});
        if(auto* worker=start_worker(&native_call<R,Work>::run,call.get(),0)){
            call.release();execution->attach(worker);
            return async_access::make(std::move(value),std::move(execution));
        }
        // A failed native launch has not consumed or invoked the record.
        work=std::move(call->work);
    }
    if(bits&unsigned(std::launch::deferred)){
        value->defer(std::move_only_function<void(state<R>&)>(
            [work=std::move(work)](state<R>& target)mutable{
                invoke_work(target,*work);work.reset();
            }));
        return async_access::make(std::move(value));
    }
    return std::unexpected(cx::future::launch_errc::resource_unavailable);
}
template<class F,class... A>requires async_arguments<F,A...>
auto launch_task(std::launch policy,F&& function,A&&... a)
    ->cx::future::launch_result<std::invoke_result_t<std::decay_t<F>,std::decay_t<A>...>>{
    return launch_task_on(cxcrt_launch,policy,std::forward<F>(function),std::forward<A>(a)...);
}
}
namespace std{
template<class F,class... A>requires cx::detail::future::async_arguments<F,A...>
auto async(launch policy,F&& function,A&&... a)
    ->future<invoke_result_t<decay_t<F>,decay_t<A>...>>{
    auto value=cx::detail::future::launch_task(policy,std::forward<F>(function),std::forward<A>(a)...);
    if(!value)terminate();return std::move(*value);
}
template<class F,class... A>requires cx::detail::future::async_arguments<F,A...>
auto async(F&& function,A&&... a)
    ->future<invoke_result_t<decay_t<F>,decay_t<A>...>>{
    return std::async(launch::async|launch::deferred,std::forward<F>(function),std::forward<A>(a)...);
}
}
namespace cx::future{
template<class F,class... A>requires cx::detail::future::async_arguments<F,A...>
auto try_async(std::launch policy,F&& function,A&&... a)
    ->launch_result<std::invoke_result_t<std::decay_t<F>,std::decay_t<A>...>>{
    return cx::detail::future::launch_task(policy,std::forward<F>(function),std::forward<A>(a)...);
}
template<class F,class... A>requires cx::detail::future::async_arguments<F,A...>
auto try_async(F&& function,A&&... a)
    ->launch_result<std::invoke_result_t<std::decay_t<F>,std::decay_t<A>...>>{
    return try_async(std::launch::async|std::launch::deferred,std::forward<F>(function),std::forward<A>(a)...);
}
}
