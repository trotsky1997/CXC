# 自有 list 与 forward_list

freestanding `<list>`、`<forward_list>` 和 `import std` 已接入自有 owning linked containers。实现为 `sdk/runtime/include/cx/linked_container.hpp`、`list.hpp` 和 `forward_list.hpp`；无后缀 overlay 位于 `sdk/libstdcxx/cxlib/list` / `forward_list`，hosted 分支继续 include_next。cx/std.hpp 与 std.cppm 公开相同实现。全部为 header-only，沿已有 SDK 头/overlay 装配，无新增 cpp 包源。

list 拥有双向节点，内嵌哨兵不构造 T，支持双向与反向迭代、size、front/back、push/emplace/insert/erase/pop 的前后及位置入口。forward_list 拥有单向节点，内嵌 before_begin 哨兵不构造 T，支持 forward iterator、before_begin、front、push/emplace/pop_front，以及 insert/emplace/erase_after。两者都提供默认/count/fill/iterator-sentinel/from_range/initializer_list 构造、copy/move/赋值、get_allocator、clear/resize/assign/range 更新、reverse/swap、remove/remove_if/unique 和比较。forward_list 保留标准形状，不公开 size()。

节点通过现有自有 allocator 分配；单节点构造 guard 在 T 构造抛出时释放原始节点。新节点构造成功后才链接进容器。count/range 插入、copy/assign 和 resize 增长先构造完整临时链，再接入或交换，因此部分构造失败会释放临时节点并保留目标内容。T 只需 noexcept destruction，不要求可搬移或可赋值；直接 emplace 的不可移动对象同样可用。当前 allocator 模板范围为 std::allocator<T>，不扩展任意有状态 allocator。

splice/splice_after 支持全链、单节点和范围，以及相应右值转发；默认 allocator 允许直接转移节点所有权，不复制、移动或重新构造 T。源和目标的实际节点计数同步更新，移动构造/赋值后源为空。有效元素 iterator/reference 在其他节点插入、splice、reverse、sort、merge、swap 和 move 中保持对象地址，并随节点进入其新容器；被 erase/clear/析构的节点借用失效。容器自身的 end/before_begin 哨兵不随节点转移。

range splice 使用对应标准区间规则：list 为 [first,last)，forward_list 为 (before_first,last)。目标位置需属于目标容器，源迭代器需来自源容器，且不能将节点插入其自身范围内部。常见无作用的自转移位置直接返回，内部重叠范围被拒绝。erase 范围同样要求合法可达的迭代器；不为任意悬空或跨容器迭代器建立额外所有权跟踪。

merge 接受已按同一比较器排序的链，稳定合并并清空源；sort 提供稳定的节点插入排序子集。二者都不分配节点或搬移 T，支持不可移动元素。若比较器抛出，已经重排/转移的部分保留，但所有节点仍被有效容器拥有、可继续 clear/析构或再次排序。当前 sort 最坏比较次数为 O(n²)，没有宣称标准完整 O(n log n) 复杂度；本批先交清晰可用的排序语义。reverse 不调用用户代码，swap 仅交换链所有权。

remove/remove_if 将匹配节点暂存于本地链，待遍历结束才析构。这保留 remove(front()) 等 value 别名在遍历期间的寿命。unique 删除相邻等价的后续节点，返回删除数；free erase/erase_if 返回实际删除数。

空访问、非法 end/before_begin 解引用、无效 pop/erase 及可识别的 splice 前提违反，在此 freestanding profile 下 std::terminate。分配失败沿当前自有 allocator/new 行为。没有宣称完整 constexpr、所有扩展 allocator 行为或任意无效迭代器诊断。本批同时让既有 stack/queue 将自有 list 识别为节点容器，保留不可移动元素的直接 emplace 路径。

SDK 单元测试源码和 sdk/tests/run.py 已登记，本批没有编译或执行：

- `list_owned_unit.cpp` / `cxlib-list-owned`：双向/反向访问、更新、别名 remove、range/resize/assign、copy/move/swap、元素地址、allocator 和比较。
- `forward_list_owned_unit.cpp` / `cxlib-forward-list-owned`：before_begin/after 规则、范围顺序与返回位置、remove/unique、resize/赋值、迭代与节点移动。
- `linked_splice_sort_unit.cpp` / `cxlib-linked-splice-sort`：不可移动元素的 stable sort/merge、跨链及自范围 splice、节点地址和迭代器保留。
- `linked_lifetime_failure_unit.cpp` / `cxlib-linked-lifetime-failure`：元素寿命、remove 的 value 别名、throwing-move/不可赋值元素、over-alignment、list-backed 适配器；启用异常时还覆盖构造/复制/resize 中途失败、排序与部分 merge 失败。
- `runtime_linked_containers_module_unit.cpp` / `cxlib-linked-containers-module`：实际 std 模块的两个容器、merge/splice、unique_ptr 和 list-backed queue。
- `linked_container_error_guards.cpp` / `cxlib-linked-container-error-guards`：空访问/pop、end/before_begin、非法 after 操作与自转移重叠。

本文记录实际源码范围，不代表构建或测试执行结果。
