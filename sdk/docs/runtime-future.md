# 自有 future 共享状态

本批在 freestanding SDK 中提供自有 `<future>`，公开 `std::promise<T>`、`std::future<T>`、`std::shared_future<T>`、`std::packaged_task<R(Args...)>`、`std::future_status` 和 `std::future_errc`。标准头入口为 `sdk/libstdcxx/cxlib/future`，实现为 `sdk/runtime/include/cx/future.hpp`；`cx/std.hpp` 和 `import std` 已接入这些类型。hosted 标准头分支继续使用宿主标准库。

## 所有权与交付

`promise` 创建自有共享状态，使用 SDK 的 `shared_ptr`、mutex、condition_variable 和未构造的值槽；构造 promise 不要求默认构造 `T`。支持对象值、左值引用和 `void`。值只在成功交付时构造，最终状态销毁时只销毁已构造值。引用状态借用调用者对象，其寿命必须覆盖所有读取。

`get_future()` 只能成功取得一次消费句柄。`set_value()` 支持拷贝、移动和正常隐式转换，整个状态只能成功交付一次。`future` 只可移动，`get()` 与 `try_get()` 都消费句柄；对象值移出，引用值保留引用，`void` 仅表示完成。`share()` 将消费权转成可复制的 `shared_future`。多个共享句柄可等待同一完成状态；`shared_future<T>::get()` 返回同一状态内的 `const T&`，引用特化返回 `T&`，不会重复移动值。

销毁尚未交付的 promise，或移动赋值覆盖它的旧状态，会把该旧状态置为 `broken_promise` 并唤醒等待者。已交付状态不会因为 promise 销毁而失效。值构造放在等待 mutex 外；等待者可以在另一线程的长值构造尚未结束时超时。状态完成的发布和读取通过自有 mutex 与 condition_variable 同步。

## 等待与线程退出

`wait()` 等待状态完成；`wait_for()`、`wait_until()` 返回 `ready` 或 `timeout`。broken-promise 也是已完成状态，等待返回后由取值 API 报错。promise/packaged_task 自身不启动 deferred 任务；async 的 deferred 状态在计时等待时返回 `future_status::deferred`。实际返回时间仍受平台等待和线程调度影响。

`set_value_at_thread_exit()` 先存储值并占用单次交付权，再通过自有 `cxcabi_after_tls` 注册完成回调。该回调持有共享状态，在当前原生线程的 TLS 析构结束后发布 ready；即使原 promise 已销毁，完成记录仍保持状态存活。应从 SDK 管理且会执行 `cxcabi_finish_tls` 的原生线程使用这个入口。它不会为外部创建、未接入 SDK 退出服务的线程附加宿主回调。

## freestanding 错误入口

此 SDK 尚无跨线程任意异常传递。标准形式在无状态、重复领取、重复交付或 broken-promise 取值时调用 `std::terminate()`；`set_exception` 和 `set_exception_at_thread_exit` 明确删除。需要可恢复错误时使用实际实现的扩展：

- `promise::try_get_future()` 返回 `expected<future<T>, future_errc>`。
- `promise::try_set_value()` 和 `try_set_value_at_thread_exit()` 返回 `expected<void, future_errc>`。
- `future::try_get()` 阻塞并消费句柄，返回值形式的 expected；引用结果为 `reference_wrapper<T>`。
- `shared_future::try_get()` 阻塞但保留句柄，普通对象结果为 `reference_wrapper<const T>`，引用结果为 `reference_wrapper<T>`。引用结果仍借用共享状态或外部对象，需要保留相应所有者。
- `cx::future::result<T>` 和 `cx::future::message(future_errc)` 为错误类型别名与静态说明。

错误枚举覆盖 `broken_promise`、`future_already_retrieved`、`promise_already_satisfied` 与 `no_state`。`try_get` 的 try 表示显式返回错误，并不表示非阻塞；非阻塞探测使用零时长 `wait_for`。值构造自身的错误继续遵循当前编译配置的普通对象构造规则，不转换为跨线程异常。

本 profile 未提供 `std::future_error`、future error_category、allocator-aware promise 构造或异常对象传送；不将这些声明为空壳。实现为头文件，不增加新的 runtime cpp 链接项；原有头和无后缀 overlay 装配会安装公开入口。

## 单元测试源码

以下源码已登记在 `sdk/tests/run.py`，本批没有执行构建、测试或其他校验：

- `sdk/tests/special/future_owned_unit.cpp`：单次领取与交付、转换、值/引用/void、超时、移出、重复交付竞争、长构造期间等待、broken-promise 和移动赋值。登记名 `cxlib-future-owned`。
- `sdk/tests/special/future_shared_unit.cpp`：共享句柄、多线程共享读取、移动独占 payload、重复错误读取与引用。登记名 `cxlib-shared-future-owned`。
- `sdk/tests/special/future_thread_exit_unit.cpp`：线程退出前未 ready、TLS 析构之后交付、对象/引用/void，以及重复交付拒绝。登记名 `cxlib-future-thread-exit`。
- `sdk/tests/special/runtime_future_module_unit.cpp`：`import std` 的值与错误入口，及移动 promise 的线程消费。登记名 `cxlib-future-module`。

线程退出发布顺序和 broken-promise 的 API 语义参考 [promise::set_value_at_thread_exit](https://en.cppreference.com/cpp/thread/promise/set_value_at_thread_exit) 与 [promise](https://en.cppreference.com/cpp/thread/promise)。本文件记录的是已写入的功能源码与支持边界，不代表已运行结果。

`std::packaged_task` 已在后续功能批次接入，拥有 callable、reset 与线程退出交付的接口及边界见 [runtime-packaged-task.md](runtime-packaged-task.md)。

`std::async/std::launch` 的原生执行、延迟策略及最后消费者释放行为见 [runtime-async.md](runtime-async.md)。
