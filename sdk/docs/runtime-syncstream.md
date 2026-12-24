# 自有 native 同步输出流

freestanding `<syncstream>` 和 std 模块现已接自有 basic_syncbuf/basic_osyncstream、syncbuf/osyncstream 及 wchar_t 内存流形式。实现为 `sdk/runtime/include/cx/syncstream.hpp`，标准无后缀 overlay 为 `sdk/libstdcxx/cxlib/syncstream`，hosted 分支继续 include_next。本实现直接基于本批真实 basic_streambuf/basic_ostream、自有 string、mutex、shared_ptr 和 unordered_map，没有采用其他 RLM 同名输出覆盖。

每个 syncbuf 独立拥有待提交字符。指向同一个 wrapped streambuf 的独立 syncbuf 通过共享互斥门串行提交，每次 emit 的已接受字符作为连续片段写入；新门在需要时建立，最后一个关联缓冲销毁或转移后清理登记。wrapped 仅借用，调用者须保持它存活；普通并发修改同一个 osyncstream 对象仍需调用者串行化。直接写 wrapped 的其他代码没有自动参加这套提交协议。

默认 sync/flush 只记录待同步状态，直到 emit 或析构才提交；设置 emit_on_sync 后，sync 同时提交。成功 emit 清空已发送字符，并仅在先前有 sync 请求时调用 wrapped->pubsync。支持 emit_on_flush/noemit_on_flush/flush_emit；操纵器通过原生 streambuf 的虚接口工作，不依赖 dynamic_cast 或 RTTI。

emit 返回 false 表示缺失 wrapped、短写或同步失败。确定已发送的短写前缀被移除，未发送后缀保留，重试不会重复这段已知前缀；若字符都已发送而 flush 失败，只保留 flush 请求。启用 exceptions 的消费者中，wrapped 抛出会转为提交失败；未知的外部部分传输不具备事务回滚保证。osyncstream.emit 失败置 badbit，调用者可恢复底层状态后 clear 并再次提交。析构尝试提交后释放缓冲和同步门，不关闭 wrapped。

move 转移待提交字符、wrapped、同步门和 flush 标志；move assignment 先尝试提交原来拥有的输出，再接收新缓冲。swap 同时交换缓冲所有权与流格式/状态。新 osyncstream 使用自己的格式状态，不从目标 ostream 复制格式。当前 allocator/traits 遵循自有 basic_string 的标准 allocator 与标准字符 traits 范围，char/wchar_t 目标内存流可用；没有承诺任意用户 allocator 或完整 locale。

源码语义参照 [C++ draft syncbuf members](https://eel.is/c++draft/syncstream.syncbuf.members) 和 [syncbuf sync](https://eel.is/c++draft/syncstream.syncbuf.virtuals)。本文描述实现范围，不代表编译或运行结果。

SDK 测试源码已接 run.py，全部使用 -fno-rtti 入口，本批未编译或执行：

- `syncstream_owned_unit.cpp`：延迟 flush、emit-on-sync 操纵器、析构提交、空目标、格式隔离和 wchar_t。
- `syncstream_lifetime_error_unit.cpp`：短写后缀、flush 失败重试、move/swap/assignment 和流 badbit 恢复。
- `syncstream_threads_unit.cpp`：四个 native thread 的独立缓冲对同一目标提交，结果按完整消息解析。
- `runtime_syncstream_module_unit.cpp`：实际 std 模块的 char/wchar_t、手动与析构提交。
