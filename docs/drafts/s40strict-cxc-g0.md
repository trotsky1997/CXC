# S40strict G0 · CXC 生产清单

[逐项差异](s40strict-cxc-g0.json)绑定源路径、SHA-256、提交及变更理由。[动作顺序](s40strict-cxc-sources.json)和三个正式版本的提交可以在本地独立恢复历史清单。`entry/cxc_native` 始终编译 `dev/cppgm.cpp` 并重命名入口。其余动作与生产 Make 清单使用相同的映射。

| 输入版本 | 生产动作 | 相邻新增 | 主源改动 | 删除 |
|---|---:|---:|---:|---:|
| S40 | 719 | — | — | — |
| S40blood | 722 | 3 | 14 | 0 |
| S40header | 723 | 1 | 46 | 0 |
| S40strict 入口 | 723 | 0 | 0 | 0 |
| S40strict 首次开发快照 `484cea0d` | 723 | 0 | 6 | 0 |

S40blood 新增定义、借用和内部声明观察。S40header 新增文件搜索跟踪。开发快照改动语义检查、类模板基类观察、驱动、对象选择、ABI 及机器码核验。具体变更由提交历史和源字节共同确定。G0 的单位是直接生产编译动作。包含文件、SDK 与实际依赖需要在每个生成动作中另外校验。

## 独立重建

在具有三个发布提交历史且生产源已经提交的 CXC 仓库根目录运行以下命令。输出目录需为新目录。`--current` 会重新读取生产 Make 清单，并把本次版本与发布版本比较。

```sh
python3 -B sdk/native_strict_inventory.py --current --output ../s40strict-inventory
python3 -B dev/tests/native_s40strict_inventory_unit.py
```

若保留了三份原始普通回执，可按发布顺序用 `--receipts` 传入。`--entry-attempt` 只用于复核首次 C0 全量拒绝的目录。复核分别读取两代普通回执的源、动作、生产者记录和原始 Git blob，检查原始输入清单与本仓库公开投影的摘要一致。每轮报告的 `acceptedGeneration` 都为假。后续自举统一从 `sdk/native_self_bootstrap.py --stage S40strict` 进入，所有代次各用新目录。

## 初始拒绝与开发范围

以 S40header 第 2 代已收敛编译器作为入口，在原来 723 个生产单元上实际执行 Strict。首轮 723 次语义拒绝，未进入链接。共显示 46,209 条诊断，其中 722 个单元达到 64 条显示上限。

| 每个动作的首个拒绝位置 | 动作数 |
|---|---:|
| `cstddef:12` | 570 |
| `utility_core.hpp:73` | 62 |
| `target_model.h:70` | 40 |
| `native_exception_base.hpp:6` | 12 |
| `native_string_fwd.hpp:6` | 11 |
| 其余 | 28 |

开发中已用真实 SDK 分别编译 `cstddef`、`cstdint`、系统 ABI 的 `cerrno` 和原始 `support/wasi_heap.cpp`。其中空单元、枚举运算符声明和弱只读常量各有单独的 Strict 正反例及链接执行。一个头通过后，使用它的单元仍可能遇到其他拒绝。仅在 G3 和 G4 独立构建及验收全部通过后才能报告 Strict 双代自举。

## 按生产动作复查

`5285c220` 保留 723 个生产动作，主源相对 S40header 累计变更 15 个。用已验证的 S40header 编译器编译更改过的驱动及其实际依赖并内部链接，得到 Linux x86-64 开发驱动 `6e12c3ee82b557dab53ba88f2a0e7bfbac71f4381ac00eb4bbda0a5081180f2a`。使用真实入口 `sdk/native_self_bootstrap.py --stage S40strict`，全部 723 项均开启 Strict。3 项接受，720 项拒绝，零超时。719 项达到 64 条诊断上限，不据此估算后续错误总数。首个拒绝位于 `entry/cxc`，第一代链接未执行。

| 已接受动作 | 该次 ELF 字节 | 独立检查 |
|---|---:|---|
| `types/fundamental_type` | 11,272 | 11 个函数，13 次调用，5 次聚合构造，33 个只读地址，3 个弱定义组。6 字节返回只加载 4+2 字节。 |
| `preprocess/expr/pp_arithmetic` | 9,416 | 11 个函数，25 次调用，37 个数值操作，含 5 处除法或取余和 3 处移位。 |
| `support/wasi_heap` | 456 | Linux 配置下的空翻译单元。 |

两组有函数的生产动作均用独立调用方做链接和运行检查。可在安装了对应 SDK 的 Linux 环境中运行 `dev/tests/native_s40strict_byte_cli.py` 与 `dev/tests/native_s40strict_integral_cli.py`，各传入 `--cxc` 和独立的 `--directory`。保留源位置的对象随源路径长度变化。单项验证不计作已完成的 N1。

| 每个拒绝动作的首条诊断 | 动作数 |
|---|---:|
| `cx/owned_char_storage.hpp` | 434 |
| `cx/native_exception_base.hpp` | 84 |
| `cx/inline_object_slot.hpp` | 83 |
| `utility` | 43 |
| `cx/native_numeric_limits.hpp` | 13 |
| `cx/iosfwd_declarations.hpp` | 12 |
| 其余 | 51 |

此表按原始动作顺序每项只计一次。头文件单独编译与完整动作分开记录。同一声明在完整生产上下文可能有额外的实例化、布局或运行时需求。

## 分离声明需求与实际发射

`5b412d7b` 的 Linux x86-64 开发驱动 SHA-256 为 `1689ab5a965af8fb6a4b0347624a26efd7be4e22656b3536b936029ae29261ff`。对同一 723 项清单启用 `--stage S40strict`。723 项均尝试，3 项通过，720 项拒绝，零超时。通过的仍为上述三个单元，首代未进入链接。719 项达到 64 条显示上限，不能用显示总数估算剩余缺陷。

比较相同动作的首个诊断，577 项的位置或原因发生变化。以下按上一轮分组说明变化。

| 上一轮首拒 | 动作数 | 本轮首拒 |
|---|---:|---|
| `cx/owned_char_storage.hpp` | 434 | 400 项在 `cx/native_string_view.hpp`，34 项在 `cx/native_char_traits.hpp` |
| `cx/inline_object_slot.hpp` | 83 | 全部在 `cx/native_allocator.hpp` |
| `utility` | 43 | 22 项在 `cx/array.hpp`，18 项在 `cx/native_string_view.hpp`，2 项仍在 `utility`，1 项在 `cx/native_optional.hpp` |

本轮合计 432 项首先拒绝 `cx/native_string_view.hpp` 第 19 行的异常声明。单独包含视图时，对应函数没有调用。在只包含 `<string>` 的对照中，语义分析为 `substr` 记录了一次调用。后续须区分未发射的调用链与实际运行路径。

`4ba02c31` 另行修复了对象模式下的委托构造。未被使用的内联包装函数曾向 ELF 引入无关的外部依赖，导致仅返回 42 的程序无法链接。修复后直接调用、全局初始化、默认实参及显式保留四个样例与原对象逐字节一致。跨单元调用仍需提供定义。无字符串操作的 `<string>` 样例由 13,096 字节减至 2,152 字节。该项为普通编译回归，未计入上述 Strict 生产通过数。

## 全量复查之后的定向验证

`add45d5e` 对应 Linux x86-64 开发驱动 SHA-256 为 `0f1afa6b1ea524490befc23625cce1d66553f98fa70374e9cfb58a5e2c5531b1`。同一份 CX 计划中的 [首个生产动作](https://github.com/trotsky1997/CX/blob/codex/m2-s40strict/docs/drafts/s40strict-cx-production-attempt.md) 已经过数组头，首拒在 `cx/native_span.hpp` 第 14 行。下表列出各项接入时的 Linux 定向用例。各行使用不同开发快照，数量不计入 723 项全图。

| 能力边界 | 可重放用例（位于 `dev/tests`） | 实测结果 |
|---|---|---|
| 未调用的数组比较、元组投影和数组转换 | `native_s40strict_extent_comparison_cli.py`、`native_s40strict_extent_projection_cli.py`、`native_s40strict_extent_conversion_cli.py` | 分别 5、8、9 个正向对照，38、32、39 个拒例。最后一组包含未修改的 `<array>` |
| 比较分类值与空标签 | `native_s40strict_ordering_cli.py` | 4 个程序均链接并返回 42，24 个普通编译合法的拒例和 32 个报告或 ELF 变异均被拒绝 |
| 位运算的类型约束与函数定义 | `native_s40strict_bit_algorithms_cli.py` | 5 个程序均链接并返回 42，41 个拒例。含完整 `<bit>`，真实调用仍须单独证明 |
| 空分配器与静态布尔成员 | `native_strict_allocator_declarations_cli.py`、`native_strict_empty_storage_unit.cpp` | 普通和 Strict 对照 53 组。空对象有单字节槽，无可读字段。默认初始化与值初始化分开核对 |
| 字符串视图片段、填充回调、格式化回调 | `native_s40strict_dormant_view_cli.py`、`native_s40strict_view_writer_cli.py`、`native_s40strict_view_emitter_cli.py` | 分别 5、4、4 个正例与 34、36、43 个源码反例。最后一组在 `37b04299` 验证等价的定长字段，完整十进制转换仍有独立的模板和运算阻塞 |

对象模式中的常量初始化也已移除无关的运行时构造调用。仅包含 `<string>` 并返回 42 的普通对象从 2,152 字节减到 1,784 字节，仍保留 4 个有符号的分类常量和 2 个布尔成员。严格模式下同一样例在 `37b04299` 的首个阻塞点为 `cx/decimal_digits_core.hpp` 的容量参数。

### 十进制工作记录与回执复核

`a8936d47` 在 Linux x86-64 使用开发驱动 `a4401cdfeae70b2e7bd32c2082eb6e18257a1d594b9151ee9adb48cc9f8fcb18`。驱动来自 S40header 的普通自举和依赖失效后的增量编译。全图生产动作都显式使用 Strict，未生成 N1。

- 共 723 次尝试，720 次编译拒绝，0 次超时。原回执 SHA-256 为 `81e416a0e92f8d923ec7edde5da8ce915ba273832fac7b57e0fcb84c4891f6ba`，其中 3 项生成对象，2 项通过核验。
- `types/fundamental_type.cpp` 的 11,272 字节对象被物理报告读取器误拒。字节记录及私有无符号常量共用只读节。读取器漏掉了新版常量元组的标签字段，并把真实的 3 个本地常量当作了互斥证据。`2444488a` 修复读取器，逐符号检查类型、可见性、尺寸、占用区间与值。在原始目录对 3 份完整产物分别调用 `verify_strict_object`，均返回真。未改写原回执。生产源码及改名版均通过调用方链接运行，各补 15 个报告变异。
- 与 `5b412d7b` 相比，538 个动作首条错误的位置或原因发生变化。按文件统计，首拒集中于 `native_exception_base.hpp` 269 项、`decimal_representation.hpp` 238 项、`native_unique_ptr.hpp` 80 项、`native_char_traits.hpp` 34 项、`native_span.hpp` 21 项。719 项达到 64 条诊断上限。消除首拒后还要检查后续失败。

| 已验证的声明范围 | 新增测试入口 | 本轮证据 |
| --- | --- | --- |
| 视图范围的类型转换及动态长度常量 | `native_s40strict_span_inputs_cli.py` | 6 组对照与 35 个拒绝例，另含报告和物理常量变异 |
| 空可选值、未调用的拥有者与对象标签 | `native_strict_optional_declarations_cli.py` | 58 组。已安装 SDK 的 `<optional>`、`<array>`、`<compare>` 与 `<bit>` 可在同一单元包含 |
| 十进制工作记录、进位与二进制展开 | `native_s40strict_decimal_digits_cli.py`、`native_s40strict_decimal_expansion_cli.py` | 7 与 5 个正例、47 与 59 个源码反例，各拒绝一组多输入。含实际 `decimal_digits_core.hpp`，仅发射 `main` |
| 绑定真实数字工作记录的嵌套输出回调 | `native_s40strict_decimal_formatter_cli.py` | 5 个正例、24 个普通可编译反例和一组多输入拒绝。未证明浮点转换在任意运行时输入下安全 |

### 异常、视图与舍入区间

在 `790ae4f7` 上再次实编 723 个单元，开发驱动 SHA-256 为 `94a168fdc86d4b38fd4e28cccfa02af18b00df70028823d727ce29d8e70dd7d0`。回执 SHA-256 为 `68bf4ee669f0e32dbabba21430755462e6910b06173daa3ae22f4ef8417459b0`。3 项通过，720 项拒绝，0 超时。21 项原先首先遭拒的范围类模板不再占据首条诊断，首拒改为字符策略。这次扫描仍有 269 个单元首先在异常基类遭拒。

`9bb7de04` 对这 269 个单元单独重放，开发驱动 SHA-256 为 `e14e716138656e6ab0e07bd93e90746bb539e1918cf931cbd88b298fdb69035b`。全部越过原首拒，仍有 269 项拒绝，0 超时。其中 183 项首拒移到十进制表示，70 项移到唯一所有权指针，11 项移到标准异常 ABI，另有分配器 3 项、工具头 2 项。这里仅记录新编译器下的子集，不能与前次其他 454 项拼成同版验收。

- 已安装 SDK 的 `<exception>` 核对 21 个不发射的函数与 11 个引用，64 组声明对照及 20 个回执变异。补充 42 组包含顺序和使用对照，包括 4 个相关头的全部 24 种排列。
- `<span>` 覆盖 47 个成员、6 个推导指引和 2 个字节视图。4 组正例完成普通和严格模式链接运行，拒绝 68 个普通可编译反例。`c1ee9859` 另有 7 组组合正例和 24 个拒绝例。
- 未调用的指数长度与十进制风格有 3 个正例和 18 个拒绝例。未选择的十进制比较及最短表示有 4 个正例、46 个普通可编译反例和一组多输入拒绝。真实实例的使用及运行时输入范围另行验收。

### 浮点分类、所有权声明与范围组合

`9bcb50c1` 的开发驱动 SHA-256 为 `9f25ab71d8f55091cd27809df9539cc1dbf9e8b7099123619766d0834b1bc10d`。3,900 个输入与该提交一致。采用 Linux x86-64 安装版及 `--stage S40strict` 执行 723 项，回执 SHA-256 为 `1dafae77ed8377e3318c013f2d3e15cfbc5c21532cb0fccdfd25d938f7faaac8`。通过 `types/fundamental_type`、`preprocess/expr/pp_arithmetic`、`support/wasi_heap`，720 项拒绝，0 超时，719 项达到 64 条诊断上限。首拒分布只用于安排后续工作，尚未链接 N1。

| 首个拒绝位置 | 单元数 |
|---|---:|
| `cx/native_char_string.hpp:19` | 426 |
| `cx/native_unique_ptr.hpp:64` | 130 |
| `cx/native_char_traits.hpp:5` | 28 |
| `algorithm:100` | 21 |
| `cx/native_shared_count.hpp` | 20 |
| `cx/native_allocator.hpp` | 15 |
| 其他位置 | 80 |

以下记录来自各改动的独立 Linux 测试。实际生产代码中使用到的对象、调用和转移仍须逐项证明。

- `native_s40strict_float_predicates_cli.py` 核对 3 个读取函数、15 个判定、一个隐式移动及 18 条调用。2 个正例均只发射 `main`，拒绝 39 个普通可编译反例。
- `native_strict_unique_declarations_cli.py` 完成 110 组对照，核对 36 个未发射函数、8 个依赖类型与 10 个特化缓存键。具体对象和回调式释放仍拒绝。
- `native_s40strict_range_access_cli.py` 验证 5 组普通与 Strict 物理对照和 48 个拒例。公共范围头只含 `main`、一个 8 字节长度常量与 5 个单字节空对象。
- `native_s40strict_allocator_forward_cli.py` 验证前置声明和分配器定义的两种顺序，7 组正例均链接运行，13 份普通可编译的额外请求全部拒绝。

### 字符串闭包与全图复查

在 `8eb74b14` 的 3,933 个驱动输入上，用 Linux x86-64 安装版显式选择 `--stage S40strict`。驱动 SHA-256 为 `adea3c046aa9dd04c5085e2371865128e23ae78d2b49fe3430ffd007957f655d`，回执 SHA-256 为 `866f5303e32c78d682d2ffffbe7e4f7e674108cb069cb31a40fdb81745e14469`。

723 个动作均已执行，仍为上次的 3 项通过，720 项拒绝，0 超时。717 项达到 64 条诊断上限，不能由此推算错误总量。其余 3 个拒绝单元为 `support/memory/arena`、`native/target` 和 `target/target`，各有 7、12 和 44 条诊断。未链接 N1。

| 本版首条拒绝位置 | 单元数 |
|---|---:|
| `cx/native_char_string.hpp:34` | 210 |
| `iterator:20` | 175 |
| `cx/native_unique_ptr.hpp:64` | 146 |
| `cx/native_stdexcept_abi.hpp:14` | 77 |
| `cx/native_shared_ptr.hpp:68,75` | 18 |
| `cx/iosfwd_declarations.hpp:7` | 12 |
| 其他位置 | 82 |

按生产标识追踪 `9bcb50c1` 中首拒于 `cx/native_char_string.hpp:19` 的 426 项。188 项移至同文件第 34 行，160 项移至迭代器，66 项移至异常 ABI，12 项移至其他位置。移动首错没有增加通过数。

#### 定向证据

以下为对应改动在已安装 SDK 上的定向 Linux 结果。声明通过时仍核对调用边、实际需求、LowIR 和物理产物，不能推及运行时构造或释放。

- `27e861e8` 的范围算法通过 6 组正例，拒绝 54 组普通可编译反例。原先 21 项算法首错分别转至独占指针 11 项、字符串 10 项。
- `f1860e80` 的共享所有权声明与 `<memory>` 组合验证 15 组正例、99 组拒例。`848019f8` 补充未发射的内联抛出构造及控制块证据检查。
- `217c5d2e` 的可调用对象基础声明通过 7 组正例，拒绝 64 组反例。`7674a36a` 检查 `<iosfwd>` 的 19 个模板族及 38 个别名，并独立验证 4 组标量哈希正例与 39 组拒例。
- 字符串开发期间分别验证十进制调用方 2 正 32 反、窄字符运算符 2 正 43 反、解析图 2 正 60 反、宽字符族 3 正 101 反。最终 `8eb74b14` 的 `native_s40strict_string_owner_cli.py` 覆盖 9 组组合及 37 组拒例。验证包含 `<memory>`、`<iosfwd>` 与 `<string>` 的不同先后顺序。127 个窄字符成员的函数体和外部请求均要对账。主函数之外仅允许已核实的次序常量与布尔常量。
- 后续 `e70ca108` 对流前置声明完成及嵌套别名另做 40 组检查。定向重放先前 12 项流首错，10 项移至第 27 行，2 项移至第 8 行，均仍拒绝。`f3945219` 另有流位置布局 12 正 27 反、既有位置声明 7 正 34 反。`bf8a626f` 的文本哈希检查通过 5 组正例及 49 组拒例。

### 布局请求和目标解析

延续 `8eb74b14` 的 723 项全图基线。下面的定向重放按原生产标识选择，集合间可能重叠。采用对应提交构建的 Linux C++29 开发驱动，不计作 N1。

- `dc343433`、`6fde005e`、`d1de417e` 分别验证直接的枚举输出参数查找、两个字节服务的真实共享需求、枚举选择及转发。两个目标头文件现在可分别配合主函数通过。各新增入口分别检查 6 正 18 反、7 正 7 反、5 正 17 反。生产调用方 `native/target.cpp` 在 `d1de417e` 仍有 5 条拒绝。
- `f9f268ee` 的标准异常适配器检查 9 正 42 反。`36170bf5` 的异常消息布局检查 9 正 22 反。原来首先拒绝于 `native_stdexcept_abi.hpp:14` 的 77 项，62 项转至向量，6 项转至窄字符串，5 项转至异常类，4 项转至独占指针。
- `ae171185` 的迭代器检查包括 3 组正例、48 组拒例以及真实向量边界。175 项迭代器首拒中，129 项移至向量，46 项移至异常类。
- `36170bf5` 检查回调内联存储、调用及销毁等声明的 5 正 112 反。`759776b6` 再验证两个实际客户特化的 3 正 63 反。通用函数对象的堆路径尚未获准。
- `e09ad114` 的目标解析器按输入长度匹配并保留原有别名、内嵌零字节与失败时输出不变的行为。用 `dev/tests/native_s40strict_target_owner_cli.py` 单独编译两个生产单元和调用矩阵。普通 Native 的提供方对象为 7920 字节，未见外部导入，转发对象为 2336 字节，唯一导入是强函数引用。内部链接后执行返回 42。新旧实现在宿主机和 Linux Native 各比较 414916 个输入，未观察到差异。以上为普通行为基准，Strict 仍拒绝两个单元。
- `8a77a069` 新增布局证据，逐字段核实窄字符串及其存储，包含同宽字段互换、实际读取目标和尾部填充等 13 正 34 反。定向重放 `native_char_string.hpp` 首拒共 218 项，原第 34 行 210 项全部移至后续检查，其中 137 项移至向量、43 项移至异常类、7 项移至该头第 517 行。原第 517 行另有 8 项。上述重放均未新增完整单元通过。

`e09ad114` 的 G0 清单对 S40header 仍有 723 个生产单元，22 个生产源文件发生变化。新增的头文件和测试分别由依赖事实与测试入口追踪，未删除任何生产单元。
