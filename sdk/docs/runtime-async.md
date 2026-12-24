# 自有 async 与 launch

freestanding `<future>` 与 `import std` 现在公开 `std::async` 和 `std::launch`。实现入口为 `sdk/runtime/include/cx/std_async.hpp`，共享状态延续自有 future/packaged_task 的直接结果构造路径。`future_execution.hpp` 管理异步消费者的原生线程完成责任；`threads.cpp` 使用与自有 std::thread 相同的 `cxcrt_launch/cxcrt_join` 运行机制。

## 启动策略与参数

默认 overload 等同于 async|deferred：先尝试创建原生线程，原生启动失败时保留同一份已构造的 callable/参数改为 deferred。显式 async 只启动原生线程；显式 deferred 不创建线程。launch 提供标准位运算和复合赋值运算。

callable 与各参数按 decay 后类型在调用 async 的线程中拥有构造，然后以移动形式调用。支持 move-only callable/参数、rvalue-only callable、成员指针、void、普通对象和左值引用结果；需要保留外部引用时使用 std::ref。不可移动对象结果可经共享 future 借用读取。对象构造错误发生在创建任务的线程，遵循普通构造规则。

## Deferred

deferred 状态拥有待执行闭包，闭包只拥有 callable/参数，不反向拥有结果 state。第一次 wait、get 或 try_get 在当前等待线程执行它；共享消费者竞争时只有一个执行，其他消费者等待完成。wait_for 与 wait_until 不启动尚未执行的 deferred 函数，立即返回 future_status::deferred。执行已经开始后，计时等待可以 timeout 或 ready。

丢弃所有 deferred future/shared_future 只销毁尚未执行的 callable/参数，不执行函数，不创建后台线程。结果在函数结束后发布；已完成共享结果可以重复读取。

## 原生线程与所有权

原生 worker 只持有结果 state。future/shared_future 另外共享一个 external completion token，token 拥有唯一原生句柄。这样最后一个消费者释放时会完成 join，不会因 worker 自己仍持有 state 而提前返回。移动与 share 转移或复制这一完成责任；释放非最后一个共享消费者不等待未完成任务。

普通 wait/get 在返回前完成原生线程退出和 TLS 清理。计时等待通过新增的非消耗 C ABI `cxcrt_worker_wait_until(handle, absolute_monotonic_ns)` 等待整个 native worker，成功后由 token 唯一地 join；超时保留句柄以供后续等待或最后释放。多个共享等待者在 token 内协调，避免重复 join 或访问已释放句柄。

C ABI 返回 1 表示完成、0 表示截止时间到达、-1 表示句柄/系统等待错误。Linux x86-64 使用共享 FUTEX_WAIT_BITSET 与 CHILD_CLEARTID 的绝对单调时限；Windows64 等待实际线程 handle，并用 QPC 单调时间控制有限等待。因此函数返回值已存入、但线程仍阻塞在 TLS 析构时，wait_for 仍可以 timeout。

## Freestanding 边界

本 profile 尚无任意异常跨线程传送。执行 callable 或构造结果抛出异常时终止进程。标准 async 在无效策略或显式 async 无法创建线程时同样终止；这些错误有可恢复入口 `cx::future::try_async`，返回 `launch_result<T>`，即 expected<future<T>,launch_errc>。launch_errc 包含 invalid_policy 和 resource_unavailable，message 有对应静态说明。try_async 不将执行异常转换为状态错误。

当前只提供 async 与 deferred 两个 launch 位；没有额外实现策略或托管线程池。底层平台范围继承当前原生线程运行时：Linux x86-64 与 Windows64。内存分配失败继续遵循 SDK 全局 new 的行为。

## 测试源码

下列源码已登记 sdk/tests/run.py，本批没有编译或运行：

- async_deferred_unit.cpp / cxlib-async-deferred：首次等待线程、计时 deferred、不调用即丢弃、decay/std::ref、rvalue-only、共享单次执行和执行中的 timeout。
- async_native_unit.cpp / cxlib-async-native：不同原生线程、超时、完整 TLS 清理、move-only 参数/结果、不可移动共享结果、默认与组合策略。
- async_lifetime_unit.cpp / cxlib-async-lifetime：移动 future 的最后释放等待、非最后 shared_future 不等待、最后共享消费者等待。
- async_launch_boundary_unit.cpp / cxlib-async-launch-boundary：内部 native launcher 边界使用不启动线程的固定失败函数，覆盖资源错误、原样 fallback、不启动显式 deferred、无效策略与位运算。
- runtime_async_module_unit.cpp / cxlib-async-module：import std、async/deferred、shared_future、launch 位运算及 fallible API。

策略、deferred 执行和线程等待的接口约定参考 [C++ draft async](https://eel.is/c++draft/futures.async)，共享状态释放语义参考 [C++ draft futures.state](https://eel.is/c++draft/futures.state)。异常与平台限制按上文 freestanding profile 明确收窄。本次交付只有功能源码、测试源码及入口登记，没有运行结果。

原有 `<cx/async.hpp>` 与 `cx.async` 模块仍公开 `cx::async::pool`；标准 async 使用独立的 `std_async.hpp`，两条公开入口保留各自既有用途。
