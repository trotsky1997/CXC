# 自有 timed 与 recursive mutex

freestanding `<mutex>` 与 `import std` 新增自有 `std::timed_mutex`、`std::recursive_mutex` 和 `std::recursive_timed_mutex`。实现为 `sdk/runtime/include/cx/mutex_variants.hpp`；标准 mutex overlay 接入它，`cx/std.hpp` 使用标准头路径，std.cppm 导出三个类型。普通 mutex、lock_guard、unique_lock 与 call_once 继续来自既有 cx/mutex.hpp。

## 原生所有权与等待

三种类型共用自有 native_owned_mutex 状态，以实际 native thread ID 作为 32-bit 所有权字。CAS acquire 获取空闲所有权，最终 unlock 以 release 清空并唤醒等待者。阻塞 lock 复用 cxcrt_wait32；相对与绝对计时方法复用 timed_wait32 和既有单调截止时间转换。没有额外托管句柄或宿主 mutex。

try_lock 不申请另一个内部 mutex；非正相对时长与已到期绝对时刻均先尝试一次非阻塞获取。相对等待保持同一个单调 deadline，绝对等待在醒来后重新读取调用者 Clock。当前原生等待平台为 Linux x86-64 与 Windows64。

最终释放唤醒所有等待者。计时等待者可能在被唤醒时放弃，这样不会由它消费唯一通知而留下无所有者、仍睡眠的其他竞争者。实际运行调度仍可能让计时函数晚于期限返回；本批没有做性能调优或测量。

## 递归与 RAII

recursive_mutex 和 recursive_timed_mutex 允许同一 native thread 逐层获取，只有等量 unlock 后才把所有权交给其他线程。部分 unlock 不释放其他线程。递归计数保存在当前所有者内，达到 size_t 上界后 try 形式返回 false，阻塞 lock 在本 profile 下终止。

timed_mutex 不提供递归语义。调用者应遵守标准互斥锁的所有权与对象寿命前提；错误线程 unlock 和非递归 lock 重入在本 profile 下终止。持锁线程退出或仍被使用时析构对象不属于受支持用法。

此前已有的 unique_lock 定时构造、try_lock_for 和 try_lock_until 现在可直接用于这两种 timed 类型。recursive_mutex 可配合 lock_guard/unique_lock，condition_variable_any 可在只持有一层所有权时等待；等待不会替调用者一次释放多层递归获取。本批不公开平台 native_handle 扩展。

## 测试源码

四组源码已登记 sdk/tests/run.py，本批未编译或运行：

- timed_mutex_owned_unit.cpp / cxlib-timed-mutex-owned：constexpr 初始化、零/负/过期尝试、真实持锁线程下超时、定时 unique_lock、锁后数据发布、多竞争者唤醒。
- recursive_mutex_owned_unit.cpp / cxlib-recursive-mutex-owned：重复获取、逐层释放、其他线程 try/block、嵌套 lock_guard 与 condition_variable_any。
- recursive_timed_mutex_owned_unit.cpp / cxlib-recursive-timed-mutex-owned：同线程定时递归、部分释放仍不可获取、其他线程超时与最终成功、定时 RAII。
- runtime_mutex_variants_module_unit.cpp / cxlib-mutex-variants-module：import std 的三种类型、timed unique_lock 和原生线程互斥访问。

递归所有权约定参考 [C++ draft recursive_mutex](https://eel.is/c++draft/thread.mutex.recursive)，计时与递归计时约定参考 [C++ draft timed mutex requirements](https://eel.is/c++draft/thread.timedmutex.requirements)。本文件只记录功能源码与 freestanding 边界，不代表执行结果。
