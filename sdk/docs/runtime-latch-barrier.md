# 自有 latch 与 barrier

freestanding `<latch>`、`<barrier>` 公开自有实现，入口为 `runtime/include/cx/latch.hpp` 与 `barrier.hpp`。标准无后缀 overlay 分别选择 hosted include_next 或自有头；`cx/std.hpp` 使用标准头路径，现有 std.cppm 的 latch/barrier 导出接入同一实现。两者都沿用 SDK 自有 mutex、condition_variable 与 Linux x86-64 / Windows64 native 等待，不使用宿主协调对象。

## Latch

latch 维护完整非负 ptrdiff_t 范围的逻辑计数，max 为 PTRDIFF_MAX。计数与原生 32-bit wake word 分开，因而大计数和大 update 不被截断。构造零计数对象立即开放；count_down 支持零更新与批量更新，归零时唤醒全部等待者。arrive_and_wait(update) 先倒数再等待，try_wait 使用 acquire 读取而不申请状态锁。

各次倒数通过自有 mutex 汇集先前写入，最终 release 发布零计数；等待登记与 count_down 在同一门内协调，避免检查计数与进入等待之间丢失通知。对象单次使用，开放后不会重新闭合。constexpr 构造保留，测试源码包含 constinit 零计数对象。

## Barrier

每个 phase 分为收集、执行 completion、发布下一 phase。arrive(update) 原子地消费当前 phase 的计数；最后一次 arrival 在当前调用线程执行 completion，且即使没有 wait 也执行它。用户 completion 在状态 mutex 外运行，完成后重新进入状态门，重置下一 phase 计数、release 发布新 generation 并唤醒等待者。进入后续 phase 的 arrival/drop 会等待这次发布。

completion 类型需可移动、可析构且可无异常调用。支持 move-only completion，默认 completion 无动作。arrive_and_drop 同时减少当前计数和后续 phase 的预期计数；全部参与者 drop 到零后不能再进行新的 arrival。

arrival_token 仅可移动，记录同一 barrier 的 phase；wait 消费 token。支持跨线程移动交接、当前 phase 等待，以及上一 phase token 的立即返回。completion 中可等待上一 phase 的 token。外部调用者仍需满足标准 token 与对象寿命前提：不要在对象析构时并发使用它，也不要用同一 token 重复 wait。外来、已移动或已消费的 token 在此 profile 下终止。

等待返回后可观察到该 phase 的 completion 发布。自有实现选择总由最后一次 arrival 执行 completion；当前没有委托 completion 到独立工作线程或线程池。

## 边界与测试源码

负计数、过量倒数、非正 barrier update 及失效 token 继续终止，不引入异常跨线程传送。latch 的最大值现在等于类型上界；旧 large guard 源改用对当前计数 1 施加 max 更新，不再构造不可表示的 max+1。

本批只写源码，未编译或运行以下已登记 source cases：

- latch_owned_unit.cpp / cxlib-latch-owned：零计数、PTRDIFF_MAX 批量倒数、零 update、数据发布、多等待者、arrive_and_wait。
- barrier_phases_unit.cpp / cxlib-barrier-phases：重复 phases、completion 发布、加权 arrive、drop 改变后续计数、token move/赋值/跨线程交接及大计数。
- barrier_completion_unit.cpp / cxlib-barrier-completion：move-only completion 资源寿命、completion 中等上一 phase、参与者退出后的复用及原生最后 arrival 线程。
- runtime_latch_barrier_module_unit.cpp / cxlib-latch-barrier-module：import std 与两种协调对象的实际协作。

接口约定参考 [C++ draft latch](https://eel.is/c++draft/thread.latch) 与 [C++ draft barrier](https://eel.is/c++draft/thread.barrier)。本文件描述功能源码与入口，不代表执行结果。
