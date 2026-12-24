# 自有 inplace_vector 固定容量容器

freestanding `<inplace_vector>` 与 `import std` 已接自有 `std::inplace_vector<T,N>` 的实际首批功能。入口为 `sdk/runtime/include/cx/inplace_vector.hpp`，零容量专化为 `inplace_vector_zero.hpp`，无后缀标准 overlay 为 `sdk/libstdcxx/cxlib/inplace_vector`。`cx/std.hpp` / `std.cppm` 公开同一类型，hosted 分支继续 include_next。组件为 header-only，沿现有 SDK 头与 overlay 装配流程安装，不新增 cpp 包源。

非零容量的元素存储位于容器对象内部，按 alignof(T) 对齐；容量始终为 N，没有 allocator、堆缓冲、观察者节点或容量增长。未使用的存储不构造 T。只有成功 construct_at 后才增加 size，pop/clear/析构逆序销毁实际存活元素。元素自己拥有的字符串或 unique_ptr 等资源不属于容器存储分配。原生 size 和 difference 的可表示范围限制最大静态容量。

公开大小/容量/数据、可写与 const 连续迭代器、反向迭代器、operator[]/at/front/back，支持默认、count、count/value、iterator/sentinel、initializer_list、from_range、copy/move 构造及赋值。提供 emplace_back/push_back、try_emplace_back/try_push_back、unchecked 追加、pop/clear、resize、emplace/insert/count/range/insert_range、erase 单项/范围、append_range、assign/assign_range、swap、相等比较和 erase/erase_if。reserve 仅处理容量前提，shrink_to_fit 不改变任何存储。

try API 使用当前 C++26 的 `optional<T&>` 返回形式：容量满时为空，不调用元素构造，也不消费右值参数；成功时借用新元素。为此在 `cx/optional_ref.hpp` 添加了真实 reference 专化，并由现有 optional.hpp 接入。它只存储指针，支持空状态、lvalue 绑定、cv 安全转换、复制/移动借用、重新绑定、reset/emplace/swap、访问和普通 monadic 路径；不接受从临时对象直接建立引用。它不拥有、不析构 referent，const optional<T&> 仍可访问可写 T。此处没有声明引用 optional 的所有后续标准细节或提升完整特性宏。

当前非零容量元素范围沿自有 vector 的搬移限制：T 必须是无 cv 的非数组对象，且 move construction、move assignment 和 destruction 均 noexcept。构造和复制仍允许抛出。单次尾部构造失败不增加 size；构造函数、resize 和 append 的后缀 guard 清理已完成构造部分；中间插入与批量插入先把输入暂存在局部固定容量缓冲，之后才用 no-throw 搬移打开位置。copy/assign 的暂存失败保留原内容。若用户自定义 swap 抛出，公共前缀可能已经交换，但全部元素寿命与大小仍有效。没有提供一般 throwing-move 元素的保证。

move 是逐元素搬移，目标拥有自己的内嵌存储；源 size 保留，源元素处于其类型规定的 moved-from 状态。旧 iterator/reference 不随对象移动。swap 交换元素值与长短后缀，不交换对象的存储地址。尾部追加只使旧 end 失效；插入和 erase 的位置及其后缀引用/迭代器失效，clear/析构使全部元素借用失效。返回的 optional<T&> 遵守相同借用寿命。

N=0 是无数据成员的独立专化，没有 size 字段，也不要求 T 默认构造或搬移；容器为空、trivially copyable、trivially default constructible。data/begin/end 返回 nullptr；clear、resize(0)、reserve(0)、空范围更新和 swap 均无元素操作。try 追加直接返回空。零容量基础操作支持 constexpr。

本批非零容量手动对象存储的操作为运行期实现，没有宣称完整 constexpr inplace_vector，也没有宣称标准对非零容量各类 trivial special member 的全部传播规则。容量超限、访问越界、非法位置/范围、空 pop 和 unchecked 容量前提违反在此 freestanding profile 下 std::terminate，沿当前运行库边界处理，不借宿主 bad_alloc 抛出路径。高级比较和一般 throwing relocation 留待后续。

SDK 单元测试源码和 run.py 入口已登记，本批没有编译或执行：

- `inplace_vector_owned_unit.cpp` / `cxlib-inplace-vector-owned`：对象内存储地址、连续访问、插入/范围/erase、别名输入、resize、swap、赋值、try 借用和固定地址。
- `inplace_vector_lifetime_unit.cpp` / `cxlib-inplace-vector-lifetime`：逆序析构、move 源/目标寿命、满容量参数保留、unique_ptr、over-alignment、N=0 triviality 和 reference optional 重新绑定。
- `inplace_vector_failure_unit.cpp` / `cxlib-inplace-vector-failure`：容量尝试和清理；启用异常时覆盖单次构造、resize、copy、批量 insert/append/assign 的部分构造回退。
- `runtime_inplace_vector_module_unit.cpp` / `cxlib-inplace-vector-module`：实际 std 模块的容器、optional<T&>、更新与 erase_if。
- `inplace_vector_error_guards.cpp` / `cxlib-inplace-vector-error-guards`：容量、访问、前提、外部位置、反向范围、零容量和空引用 optional 错误入口。

固定容量与元素内嵌接口参照 [C++ draft overview](https://eel.is/c++draft/inplace.vector.overview)，修改操作参照 [inplace_vector modifiers](https://eel.is/c++draft/inplace.vector.modifiers)，try 返回形式参照 [C++26 try_push_back](https://en.cppreference.com/cpp/container/inplace_vector/try_push_back)。本说明记录源码实现和实际范围，不代表编译或执行结果。
