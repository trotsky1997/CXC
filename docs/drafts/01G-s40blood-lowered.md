# S40blood B1 · 前端观察达到上限后的函数依赖

在 [Cpp2 源位置映射器](../../dev/src/driver/native_cpp2_source_map.cpp) 中调整二分查找的中点后，前端遍历在 16,384 个节点处截断。普通 Native 的 `--impact-facts` 仍从优化前的 LowIR 记录了 121 个函数定义、240 条去重的直接调用关系。只有 `NativeCpp2SourceMap::segment` 的定义摘要变化，两个直接调用者是 `point` 和 `copied_range`。这组记录帮助定位改动，**不能单独授权跳过编译或测试**。

## 读取范围

[驱动观察器](../../dev/src/driver/native_lowered_impact.hpp) 将 `loweredDefinitions` 加到普通翻译单元的影响报告中。它跟踪 `-O0` 下逐个交付的函数体，也能在保留完整程序的优化路径上读取函数体。两条路径都在优化前取样。原有前端的 `work.truncated` 和 `definitionFacts.complete` 仍按各自观察结果报告。

| 字段 | 含义 |
| --- | --- |
| `schema`、`scope` | `cxc.native-lowered-definitions.v1`、`pre-optimization-lowir` |
| `reusable` | 恒为 `false`。缺失历史、报告不完整或编译上下文不一致时仍需扩大检查范围 |
| `complete`、`reason` | 成功为 `true`、`observed`。失败为 `false`，保留 `observation-budget`、`unavailable-lowering` 或 `ambiguous-symbol` 原因，`functions` 为空 |
| `functions[].name` | 该翻译单元内的链接名。按可打印 ASCII 字节顺序排列，非空，最多 1,024 字节 |
| `interfaceSha256` | [LowIR 写出器](../../dev/src/lowir/text_writer.cpp) 序列化的参数、返回类型和边界元数据摘要，参数用顺序编号 |
| `definitionSha256` | 含签名和函数体的 LowIR 定义文本摘要，省略源位置。接口变化也可能改变此项 |
| `callees`、`indirectCalls` | 直接调用目标按链接名排序去重，可以跨翻译单元，保留递归自边。间接调用只计次数，无法据此确定实际目标 |

最多记录 12,288 个函数、32,768 条直接调用关系。单个函数的规模、累计渲染字节和报告大小还有独立限制。函数数组内容最多 6 MiB，超过上限时舍弃整组观察，保留实际编译结果和回退原因。定义摘要只覆盖实际降级到 LowIR 的内容。全局初值、符号替换、间接调用目标和完整的 C++ 查找依赖仍需另行检查。跨翻译单元比较须同时保留生产动作和来源，尤其要区分不同单元的局部同名符号。还应核验[命令宏和头文件候选](01F-s40blood-lookup.md)。

## 实测

[回归脚本](../../dev/tests/native_s40blood_lowered_cli.py) 使用映射器源码的原样副本和[真实调用端](../../dev/tests/fixtures/native_lowered_facts/mapping.cpp)。调用端先执行 `reset`、`append`、`point` 并检查列号与精确映射，再组合直接调用、递归和函数指针调用的结果。实现与调用端各观察到 65 项头依赖，前端均报告 `observation-budget`。调用端的 LowIR 记录了 60 个函数、96 条直接调用关系和 1 次间接调用。

| 情形 | 对照结果 | 程序返回值 |
| --- | --- | --- |
| 基线 | `twice` 两次调用 `step_one`，报告保留一条边。`count_down` 指向自身。`through` 只有一次间接调用 | 41 |
| 生产实现 | 只改变 `segment` 的中点选择，121 个函数的接口摘要全部不变 | 41 |
| 仅函数体 | `step_one` 从加一改为加二，只有它的定义摘要改变 | 44 |
| 参数宽度 | 保留 C 链接名 `widen`，形参从 `long` 改为 `int`，本次仅其接口和定义摘要改变 | 41 |
| 命令宏 | `-DPICK=step_three` 使 `twice` 改为调用 `step_three`，只有 `twice` 的定义摘要改变 | 45 |
| 位置 | 在调用端开头插入两行，函数记录和对象字节均相同 | 41 |
| 优化 | 调用端改用 `-O2`，优化前的影响报告与 `-O0` 逐字节相同，对象从 32,400 字节变为 5,912 字节 | 41 |

在 `-O0` 下用映射器做开关对照，开启和关闭观察均得到相同的 57,056 字节对象。在 `-O2` 下用调用端做同一对照，对象也逐字节相同。两组的诊断均一致。脚本另行执行一次不带影响选项的 `-S -emit-lowir`，从 `caller.lowir` 提取七个入口，按参数顺序和间接调用签名的编号规则重新计算 14 个摘要。这个文本核对只适用于该样本中的简单签名。

还有四种边界检查。将宏指向不存在的 `missing_step` 时，语义拒绝指向第 16 行第 43 字节列，未发布对象、依赖或影响报告。12,289 个定义仍生成含全部 12,289 个函数的对象，观察结果为空并给出 `observation-budget`。仅声明的外部调用目标长 1,024 字节时保留完整链接名，长 1,025 字节时返回 `unavailable-lowering` 且无函数行。两个外部目标样本仅编译，未提供外部实现。此次未触发 `ambiguous-symbol`。

## 复现

在有 `readelf` 的 Linux 环境使用匹配的 CXC Linux x64 SDK 和全新工作目录。跨架构时可追加 `--runner /path/to/launcher`，保持工作区、仓库源和 SDK 路径一致。第二条命令从原目录读取已有报告、LowIR、对象和运行记录。

```sh
python3 -B dev/tests/native_s40blood_lowered_cli.py \
  --compiler /path/to/sdk/bin/cxc --directory /tmp/cxc-lowered
python3 -B dev/tests/native_s40blood_lowered_cli.py \
  --directory /tmp/cxc-lowered --verify-only
```

本次在 Linux aarch64 虚拟机的 Ubuntu 26.04 linux/amd64 容器中串行执行，使用只读挂载的 C0 候选。先采集主要样本，补充两项外部符号长度检查后，在全部原始记录上执行最终复核。驱动 SHA-256 为 `ca0ff6309062e297407e93b2bbec5aa876b88c72c0029352aef5c15f56a6c24e`，`summary.json` 的 SHA-256 为 `0bb23425c2d08ddd5a4733023eda8c65bbe429501e1f405a27a1eb931ad7d215`。这些数据对应本次编译器和 SDK，未作自举代际或性能结论。
