# 自有 stop_token 与 jthread

freestanding `<stop_token>`、`<thread>` 和 `import std` 现在公开自有 std::stop_source、stop_token、stop_callback、nostopstate 与 jthread。实现分别在 `sdk/runtime/include/cx/stop_token.hpp`、`jthread.hpp`。thread.hpp 接入 jthread，标准 overlay 保留 hosted include_next 分支；stop_token 和 condition_variable 的 overlay 也保留对应 hosted 分支。

## 共享停止状态

默认 stop_source 拥有新的共享状态，nostopstate 构造不分配状态。source 支持复制、移动、赋值、swap 和相同状态比较；token 支持共享、移动、swap 与比较。source 计数与 token/callback 的状态所有权分开维护：未请求且所有 source 已消失时，尚存 token 的 stop_possible 为 false；已经请求的 token 继续保持 stop_requested 与 stop_possible 为 true。

request_stop 的单次状态转换在自有 mutex 门内执行，并以 release 发布。仅首个请求返回 true；它在状态锁外同步运行仍注册的回调。后续请求返回 false，不重放回调，也不代替首个请求等待其所有回调结束。请求后的新注册会在注册线程立即调用回调。回调顺序不作承诺。

stop_callback 拥有 callback 与共享状态，注册节点嵌入对象，不为每次注册额外分配队列记录。支持 move-only 和 rvalue-callable 对象，普通 CTAD 产生拥有的 callback 类型。注册对象本身不可复制或移动，避免已登记节点换址。

## 回调寿命

析构尚未执行的注册会直接从队列移除。若自身回调正由其他线程执行，析构只等待该次调用结束；不会为了同一状态内另一个回调而等待。若回调在当前线程销毁自己的注册，析构不等待自己；请求栈中的销毁标记使返回路径不再访问已释放的节点。回调可以移除另一个尚未执行的注册，也可以在已请求状态中嵌套注册立即回调。

回调异常按标准停止回调规则终止进程。callback 构造本身的异常留在构造线程；此 profile 不引入任意异常跨线程传送。回调自析构后，用户 callable 自身同样不应再读取它已销毁的捕获成员。

## Native jthread

jthread 复用实际 std::thread/CXC native worker。构造时优先选择能接收 stop_token 的 callable 形式，否则使用普通 callable/参数形式；所有参数在构造线程中按 decay 拥有。支持 move-only 参数和 callable。默认 jthread 无线程、无停止状态。

析构 joinable jthread 时先 request_stop 再 join；移动赋值先停止并 join 旧线程，再接管新线程和对应 stop_source。移动与 swap 保持线程/停止状态配对。get_stop_source 返回可共享的停止源；get_stop_token、request_stop、join、detach、get_id、native_handle 和 hardware_concurrency 均接实际入口。

停止是合作请求，不强制终止用户函数。detach 后析构对象不会自动请求停止；外部保留的 source 仍可请求被分离线程的 token。线程执行异常和 native 启动/join/detach 错误继续遵循既有 freestanding thread 的终止边界。

## 可停止的 condition_variable_any

condition_variable.hpp 新增标准 C++20 的 wait(lock, token, pred)、wait_for 和 wait_until。停止回调只通知该条件变量；等待先登记原生节点，再复查 token，覆盖请求发生在 predicate 检查与入队之间的窗口。计时等待复用既有截止时间，返回值表示 predicate 的结果，而非单纯表示未停止。

返回时调用者的锁仍持有；重新获取锁失败时终止。普通 condition_variable 和 condition_variable_any 入口保留。当前原生平台仍为 Linux x86-64 与 Windows64，不新增外部线程运行库。本批范围是 C++20 这四类及 interruptible waits，不包含后续 inplace/never stop 类型或线程 name/stack hints。

## 测试源码登记

以下 source cases 已接 sdk/tests/run.py，本批未编译或执行：

- stop_token_owned_unit.cpp / cxlib-stop-token-owned：无状态、source 计数、已停止 token 寿命、copy/move/swap 和并发请求单一赢家。
- stop_callback_owned_unit.cpp / cxlib-stop-callback-owned：同步/立即回调、取消注册、move-only rvalue callback、互相移除、自析构与嵌套注册。
- stop_callback_concurrency_unit.cpp / cxlib-stop-callback-concurrency：别线程析构等待自身执行、销毁其他注册不等无关回调、注册和请求竞争时恰好调用一次。
- jthread_owned_unit.cpp / cxlib-jthread-owned：自动 stop/join、token 优先 overload、普通参数、移动、移动赋值、self-move 和 detach 后保留 source。
- condition_stop_wait_unit.cpp / cxlib-condition-stop-wait：predicate 中请求停止的入队窗口、已停止状态、普通通知、计时与锁保持。
- runtime_stop_jthread_module_unit.cpp / cxlib-stop-jthread-module：import std 的 stop 状态、callback、jthread 析构和可停止条件等待。

接口约定参考 [C++ draft stop tokens](https://eel.is/c++draft/thread.stoptoken)、[jthread](https://eel.is/c++draft/thread.jthread.class) 和 [interruptible waits](https://eel.is/c++draft/thread.condvarany.intwait)。本文件记录源码和 profile 范围，不代表运行结果。
