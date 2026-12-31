# S40blood B4 · 容器借用、存储转移与直接调用

普通 Native 的 `-c --typed-facts=<path>` 可以追踪选定 SDK 中局部 `std::string`、`std::vector` 与 `string_view`、`span` 的关系。观察结果附在 [借用事实](01B-s40blood-borrow-facts.md) 中。诊断仅供显式请求者查阅，编译状态、对象发布条件和 Strict 准入条件不变。

## 如何判断一次移动的影响

`dev/tests/fixtures/native_borrow_facts/owners.cpp` 中的 `moved_out` 在第 19 行从局部向量取得切片。第 20 行移动赋值把原来的存储交给外层变量 `destination`。第 21 行结束内层作用域时，元素仍由外层变量持有，第 22 行读取有效。反方向的例子见 `owner_hazards.cpp` 中的 `destroyed_vector`。第 21 行移动构造的目标在第 22 行析构，第 23 行读取才触发 `read-after-scope`。

判断依据来自语义图中的实体、规范类型和选中的重载。只写一条 `std::move(values);` 没有消费右值。调用拷贝构造函数时原借用继续留在源上。移动构造还要看到源存储成员经 `cx::rt::move` 初始化目标的同一个成员，且该成员选择了移动构造。移动赋值要求同类已跟踪对象、已选中的不抛出移动赋值和对应右值来源，旧目标上的借用单独标记为可能失效。

存储模型限定在本 SDK 的 `cx::rt::owned_char_storage` 和 `cx::rt::finite_vector_detail::owner<T>`，向量元素限基本类型。非空字符串在此实现中使用动态存储。不能将相同的转移结论推广到有短字符串内联存储的其他库。长度来自已检查的构造参数、列表元素个数，或解码后的窄字面量中首个 NUL 的位置。显式 `.data()` 和 `.size()` 必须指向同一存储。直接从容器构造视图时，还会核对委托构造或转换函数体中两个实参的来源。

对于没有基类的非联合记录，只追踪隐式默认构造的直接、不重叠且可识别的容器字段。键同时使用对象实体和字段实体。因此 `values.left` 与 `values.right`、`first.left` 与 `second.left` 的生命周期事件各自独立。

## 读取报告

`borrowFacts.schema` 沿用 `cxc.native-borrow-facts.v1`。至少有一条已完成的容器借用记录时，`scope` 为 `local-storage-views-v1`，否则仍为 `local-array-views-v1`。数组和容器可以出现在同一报告中。实体编号只在该次 typed 输出内有效。

| 字段 | 读法 |
| --- | --- |
| `storageKind` | 容器记录为 `basic_string` 或 `vector`。数组记录不含此字段。 |
| `ownerId`、`ownerFieldId`、`origin` | 借用最初指向的对象、字段及对象声明位置。独立容器的字段号为零。 |
| `holderId`、`holderFieldId`、`ownerEnd` | 最后跟踪到的持有者及其作用域终点。发生可能失效的操作后，停止追踪这笔存储的后续转移。 |
| `changes` | 按执行顺序记录与该借用有关的 `operation`、`point`、`toId` 和 `toFieldId`。复制保留持有者，移动更新持有者。 |
| `lastUse`、`readerCalls` | 最后一次使用在调用者中的位置。跨调用时，逐条给出被调函数 `calleeId`、调用点 `call` 和函数体中的转发或读取位置 `access`。 |
| `issue`、`violation` | 首个问题及触发位置。跨调用越界指向实际下标操作。只有后续读取才会报告清空、可能失效或存储已过期。 |

容器 `clear()` 后再读会报告 `read-after-clear`。对 `push_back`、超出已知长度的 `reserve`、原目标被覆盖或字符串被重新赋值，后续访问报告 `read-after-possible-invalidation`。这些操作可能改变存储或原有元素，本轮没有证明实际容量。若先按值复制元素，之后清空容器并使用副本，则最后一次借用读取仍在清空之前。

直接调用限同一语义图内按值传递同类型视图、单一返回语句、未修改形参的读取或转发，最多四条调用边。`owner_hazards.cpp` 第 72 行的切片长度为 2，经第 68 行的转发到达第 67 行的 `input[2]`。此时 `lastUse` 在第 72 行，`violation` 在第 67 行，问题为 `index-out-of-range`。

## 定向复验

使用含本次改动的 Linux x86-64 编译器和新工作目录。跨架构时追加 `--runner <path>`。

```sh
python3 dev/tests/native_s40blood_borrow_owners_cli.py \
  --compiler /path/to/sdk/bin/cxc --directory /tmp/cxc-borrow-owners
```

本轮复用数组观察的既有记录，新增三份翻译单元。脚本核对真实 SDK 依赖、源文件字节位置、函数、局部对象和字段实体、持有者变化及调用链。

| 新输入 | 源文件内的结果 | 对象字节 |
| --- | --- | ---: |
| `owners.cpp` | 8 条无问题记录。内部链接的安全入口返回 42，GNU 15.2.0 独立对照也返回 42。 | 57,864 |
| `owner_hazards.cpp` | 3 处作用域结束后读取，4 处可能失效后读取，1 处清空后读取，1 处跨调用越界。只编译。 | 56,760 |
| `owner_unknown.cpp` | 5 个无法判定的函数，另有 1 条不受影响的正常观察。只编译。 | 46,872 |

五种未知原因分别是缺少读取函数体、混用了不同对象的指针与长度、递归、超过调用上限、未建模的删除操作。每个翻译单元还保留 SDK 头内 `zeros` 和 `replace` 的两处未知，表中按源文件声明实体单独计数。三份报告均未截断。观察器所在的 `native_typed_facts.cpp` 使用 Native 自举选项编译，产出 1,106,584 字节的对象。

## 限制

每个函数最多跟踪 256 个容器及其直接字段。单份报告最多包含 256 条借用观察，状态变化与读取调用边共用 2,048 次预算。遇到不能解释的控制流、调用或赋值会撤回该函数的不完整记录，并在 `unknown` 中说明原因。本轮未覆盖一般指针别名、临时所有者、动态下标及控制流范围证明、跨翻译单元传播、任意子切片和枚举分支穷尽性。未知、截断或没有问题记录都不足以证明程序安全。后续有关临时对象、受限下标和枚举分支的实测见[第三轮记录](01D-s40blood-borrow-values.md)。
