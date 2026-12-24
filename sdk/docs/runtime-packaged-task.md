# 自有 packaged_task

freestanding `<future>` 现在公开自有 `std::packaged_task<R(Args...)>`。实现入口为 `sdk/runtime/include/cx/packaged_task.hpp`，经 `cx/future.hpp` 和标准 `future` overlay 进入，`import std` 也已导出。实现组合自有 `promise/future` 与 `move_only_function`，不调用宿主 futures 运行库。

## Callable 与结果所有权

任务按 decay 后的类型拥有 callable，支持 move-only 对象、仅允许左值调用的对象、函数指针及普通非重载 lambda 的 CTAD。默认任务无状态；移动构造和移动赋值转移 callable 与共享状态，并使源任务无状态。swap 交换整对 callable/状态，析构未执行任务会让已经领取的 future 得到 broken-promise。

`get_future()` 每代状态只可领取一次。执行前在共享状态中领取单次调用权，然后在等待 mutex 外调用 callable；并发或重复调用不会再次执行 callable。即使首个 callable 尚在运行，第二次调用也能直接得到 `promise_already_satisfied`。`get_future()` 可与正常执行同时使用。reset、移动、swap 和析构同一个任务对象仍需调用者避免与执行并发。

支持对象值、左值引用和 void 结果。对象结果直接构造进共享状态，不经额外临时移动；不可移动对象可以通过 share 后的 `shared_future<T>::get()` 借用读取。普通 future 的 get 仍需要能移出 T。引用结果借用 callable 返回的对象，需要调用者保持该对象存活。void 会丢弃 callable 的普通返回值，只发布完成。

## Reset 与线程退出

`reset()` 创建新的 promise 状态，并通过存储目标的类型专用移动入口真正移动重建 callable；不复制 callable，也不把其内部可变状态恢复成初始值。替换前构造新状态与 callable，成功后放弃旧状态。旧 pending future 收到 broken-promise；已经完成的旧结果继续可读。构造或移动 callable 自身产生的错误遵循普通对象构造规则。

`make_ready_at_thread_exit(args...)` 立即执行 callable 并存储结果，直到当前 SDK 原生线程完成 TLS 析构才发布 ready。它使用既有 `cxcabi_after_tls` 完成记录，记录拥有旧共享状态。因此在预约退出交付后 reset 或销毁任务，也不会丢失旧代结果。该入口要求线程接入 SDK 的 `cxcabi_finish_tls` 退出服务。

## Freestanding 错误边界

本 SDK 尚未提供任意异常的跨线程传送。执行 callable 或构造其结果抛出异常时调用 terminate；不将执行异常留成永远 pending 的 future，也不借用宿主 exception_ptr。标准 get_future、执行、reset 在无状态、重复领取或重复执行等错误下同样终止。

需要恢复这些状态错误时使用以下实际扩展：

- `try_get_future()` 返回 `expected<future<R>, future_errc>`。
- `try_invoke(args...)` 返回 `expected<void, future_errc>`，同步执行 callable。
- `try_make_ready_at_thread_exit(args...)` 返回同一错误类型，成功时仅预约 ready。
- `try_reset()` 返回同一错误类型；它不将 callable 移动构造错误转换为 future_errc。

本批提供标准的未限定函数签名专化，不提供 allocator-aware 构造或异常传送。std::async/std::launch 已在后续批次接入，见 [runtime-async.md](runtime-async.md)。

## 测试源码登记

以下 source cases 已登记到 `sdk/tests/run.py`，本批没有执行它们：

- `packaged_task_owned_unit.cpp` / `cxlib-packaged-task-owned`：无状态错误、CTAD、单次领取、move-only/lvalue-only callable、类型转换、值/引用/void、移动参数，以及不可移动结果的共享读取。
- `packaged_task_reset_unit.cpp` / `cxlib-packaged-task-reset`：移动重建 callable、旧代 broken-promise、已完成旧值、析构、移动赋值、swap、执行中领取 future 与重复执行仲裁。
- `packaged_task_thread_exit_unit.cpp` / `cxlib-packaged-task-thread-exit`：退出前 timeout、TLS 析构后 ready、预约交付后 reset、void 与引用结果。
- `runtime_packaged_task_module_unit.cpp` / `cxlib-packaged-task-module`：import std、任务移动进自有 thread、expected 结果和 reset 后共享消费。

reset、单次执行和退出交付的接口约定依据 [C++ draft packaged_task](https://eel.is/c++draft/futures.task)。上述异常与分配器边界是本 freestanding profile 的明确限制。交付为头文件及测试源码，没有运行构建、测试或其他校验。
