# 自有 flat_set 与 flat_map

freestanding `<flat_set>`、`<flat_map>` 及 `import std` 现在接入自有有序唯一容器。实现位于 `sdk/runtime/include/cx/flat_common.hpp`、`flat_set.hpp` 和 `flat_map.hpp`，标准无后缀 overlay 的 hosted 分支继续 `include_next`。这是 header-only 功能，沿 SDK 现有 public-header 与 overlay 装配入口安装，不添加宿主容器或额外运行库依赖。

`flat_set` 用一个自有 vector 拥有键，迭代器只读键。支持比较器、并行范围/initializer_list/from_range 构造、容器构造、插入与 emplace、二分 find/contains/count/lower_bound/upper_bound/equal_range、单项/范围/键 erase、erase_if、复制/移动、反向迭代、swap、keys、extract 和 replace。具备 is_transparent 的比较器支持透明查询与删除。

`flat_map` 拥有分离的 keys 和 values vector。普通容器构造会成对排序并去重，保留每组等价输入键的第一个 mapped 值；所有更新保持两数组等长及键值位置对应。除通用查询/删除能力，还提供 try_emplace、insert_or_assign、operator[]、at、value_comp、keys/values、成对 extract/replace。keys/values 只读容器结构；通过普通迭代器或 at 修改 mapped。迭代器产生 `pair<const Key&, T&>` 代理，const 迭代器产生 `pair<const Key&, const T&>`，支持随机访问运算、反向迭代、mutable-to-const 转换及 iter_move；键始终只读。

重复 try_emplace 在构造新 key/mapped 前返回，因此不消费传入的右值 key 或 mapped 参数。新增条目先在局部完成用户构造，再把两个对象搬入存储；insert_or_assign 对现有项同样先完成新 mapped 构造。复制也逐项在局部完成用户 copy 后再追加。元素搬移及析构使用下述 no-throw 范围。比较器等可抛路径若在批量修改、排序或 swap 中失败，会清空受影响容器以恢复有序/成对不变量；这不是保留原内容的强异常保证。普通单次查询或待插入对象构造失败发生在存储修改之前。底层分配失败沿既有自有 allocator/new 行为处理。

`sorted_unique` 容器/范围/initializer_list 入口不重排输入，要求键严格按当前比较器递增且唯一。范围插入可与既有键重合，但输入范围自身必须严格有序唯一。replace 同样接收已排好且唯一的完整存储；flat_map 两数组必须等长。违反这些运行期前提或 at 缺失键，在此 freestanding profile 下调用 std::terminate。普通构造和普通范围插入允许无序及重复输入。

迭代器复用底层自有 vector 的分配观察机制。move/swap 后既有元素迭代器随存储移动；插入、erase、clear 等的失效范围沿对应 vector 的规则。flat_map 没有可独立更改两数组长度的公开入口。extract 将存储移出并留下空容器；容器不引用原来输入缓冲。

首批公开模板形状与标准一致，但当前仅接受 `std::vector<Key>` / `std::vector<T>` 默认存储，且 Key/T 必须可 noexcept move-construct、move-assign、destruct。普通 int、自有 string 以及 noexcept 可搬移的 owning 对象是目标用途；非复制类型可用右值 insert/try_emplace/move/extract。copy 接口仅在元素可复制时提供。当前自有 vector 不支持一般 throwing relocation 或任意 allocator，因此本批不承诺自定义存储/allocator、多键 flat_multiset/flat_multimap、merge、全套 CTAD/关系运算、C++26 新增接口或一般 throwing-move 元素。初批成对排序以清晰正确的实现为主，没有引入块布局或性能优化。

SDK 功能单元源码与 `sdk/tests/run.py` 入口已登记，本批未编译或执行：

- `flat_set_owned_unit.cpp` / `cxlib-flat-set-owned`：排序/去重、比较器与透明 probe、边界、批量插入、删除、extract/replace、move/swap 观察、move-only 键与寿命。
- `flat_map_owned_unit.cpp` / `cxlib-flat-map-owned`：排序后的成对对应、重复输入保留、proxy/cv/随机访问、普通更新、透明查询、owned/move-only mapped、重复 try_emplace 的参数保留。
- `flat_container_failure_unit.cpp` / `cxlib-flat-container-failure`：资源寿命与 move 赋值；启用 C++ 异常时还覆盖 staged 构造失败、复制中途失败、比较器失败后的空且成对状态。
- `runtime_flat_containers_module_unit.cpp` / `cxlib-flat-containers-module`：实际 std 模块的 flat_set/flat_map、owning mapped 和 extract 后重新接入。
- `flat_container_guards.cpp` / `cxlib-flat-container-guards`：无序/重复 sorted_unique、输入数组不等长、非法 replace 和缺失键 at 的错误入口。

接口不变量参照 [C++ draft flat_set](https://eel.is/c++draft/flat.set) 和 [flat_map](https://eel.is/c++draft/flat.map)。本文记录源码能力及当前边界，不代表编译或运行结果。
