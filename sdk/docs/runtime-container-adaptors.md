# 自有 stack、queue 与 priority_queue

freestanding `<stack>` 与 `<queue>` 以及 `import std` 现在接入自有标准容器适配器。实现为 `sdk/runtime/include/cx/container_adaptor.hpp`、`stack.hpp`、`queue.hpp` 和 `priority_queue.hpp`。`sdk/libstdcxx/cxlib/stack` / `queue` 是无后缀标准 overlay，hosted 分支保持 include_next。cx/std.hpp 与 std.cppm 公开 stack/queue/priority_queue。全部为 header-only，沿现有 SDK 头和 overlay 装配，不新增底层容器或 cpp 包源。

stack 默认拥有自有 deque，push/emplace 追加至尾部，top/pop 操作尾部，形成 LIFO。queue 默认拥有自有 deque，尾部追加、front/pop 操作首部，back 返回尾部，形成 FIFO。两者提供 const/可写访问、empty/size、copy/move/赋值/swap、容器构造、iterator/sentinel 和 from_range 构造、C++23 push_range，以及底层容器支持的相等/三路比较。受保护成员 c 保留标准适配器形状。

默认 deque 的每个节点由自身构造 guard 管理，因此 stack/queue 可用 emplace 直接构造不可复制、不可移动元素，pop 或析构时正常释放。选择自有 vector/inplace_vector 等可搬移存储时，追加先在局部完成用户构造，再搬入容器，沿当前运行库的 noexcept move construction/assignment/destruction 范围，避免用户构造失败发生在 vector 未提交的重分配区。copy 构造按实际序列逐项追加；copy 赋值使用暂存副本。push_range 失败时，已经追加的前缀可能保留，容器和元素寿命仍有效。

priority_queue 默认拥有自有 vector，默认 less 比较器产生最大堆，greater 产生最小堆。实际构造调用 make_heap，push/emplace 调用 push_heap，pop 调用 pop_heap 后移除尾部，push_range 追加后重新成堆。top 始终提供 const_reference，避免外部修改破坏 heap。相同优先级的不同元素全部保留且可正常弹出，不承诺它们之间的稳定顺序。比较器需提供一致的严格弱序。

priority_queue 支持默认/比较器、比较器加容器、iterator/sentinel、range 加初始容器、from_range、copy/move/赋值/swap，以及基础 allocator 组合构造。比较器随容器一同复制/移动/交换。move 后主动清空源：对 inplace_vector 等保留 moved-from 元素数量的底层容器，这可避免源的任意 moved-from 值破坏原 heap；目标拥有或接收实际存储。底层随机访问容器必须满足 heap 算法的接口；初批覆盖自有 vector/deque/inplace_vector。

堆元素要求 noexcept move construction、move assignment 和 destruction。新元素的用户构造在修改原堆之前完成；该步骤失败保留原堆。比较器在重排、pop、push_range 或交换中抛出时，适配器 guard 清空受影响的容器，释放所有仍存活元素，恢复空堆不变量，不宣称保留旧内容的强保证。copy/move 比较器及分配行为遵循当前自有运行库；空 top/pop 和 queue front/back 使用 std::terminate 处理非法前提。

uses_allocator 特化随底层容器，带 allocator 的构造只在对应底层构造实际存在时启用。当前自有 deque/vector 支持其标准 std::allocator 范围；未扩展任意有状态 allocator。inplace_vector 无 allocator。提供容器/普通范围的常用 CTAD，未宣称全部高级 allocator deduction guides、formatter 或全套 constexpr 适配器能力。没有额外引入性能布局或线程同步语义。

SDK 单元测试源码与 sdk/tests/run.py 已登记，本批没有编译或执行：

- `stack_queue_owned_unit.cpp` / `cxlib-stack-queue-owned`：LIFO/FIFO、可写与 const 访问、push_range、构造/CTAD、allocator、copy/move/swap、vector 与固定容量底层、比较。
- `priority_queue_owned_unit.cpp` / `cxlib-priority-queue-owned`：实际堆顺序、重复优先级保留、最大/最小/有状态比较器、构造/范围、底层 deque/inplace_vector、move-only owning 元素与移动后源状态。
- `container_adaptor_lifetime_unit.cpp` / `cxlib-container-adaptor-lifetime`：不可移动元素直接构造、所有权、复制和移动后资源计数、pop/析构释放。
- `container_adaptor_failure_unit.cpp` / `cxlib-container-adaptor-failure`：普通资源路径；启用异常时还包含用户构造失败、复制中途失败和 heap 比较器/复制比较器失败后的资源与空状态。
- `runtime_container_adaptors_module_unit.cpp` / `cxlib-container-adaptors-module`：实际 std 模块的三个适配器、range、比较器和 unique_ptr 元素。
- `container_adaptor_error_guards.cpp` / `cxlib-container-adaptor-error-guards`：各类空访问与 pop 的错误入口。

序列适配器接口参照 [C++ draft stack](https://eel.is/c++draft/stack.defn) 和 [queue](https://eel.is/c++draft/queue.defn)。本文记录功能源码和实际边界，不代表构建或测试执行结果。
