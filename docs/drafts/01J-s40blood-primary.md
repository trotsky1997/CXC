# S40blood B1 · 观察预算用尽时的主文件位置

普通 Native 的 `--impact-facts` 在观察预算不足时增加 `primarySample`，供人查看本次编译中被观察到的函数与直接调用。**这些位置不能授权复用对象、跳过编译或缩减测试计划。** 主文件以预处理后的诊断文件名判断，`#line` 可以改变文件名和行号。位置无法证明一个声明物理上属于哪个文件。

## 观察范围

[观察器](../../dev/src/sema/native_definition_facts.cpp) 从已通过语义分析的翻译单元中取最后至多 16,384 个顶层声明根。它只调整观察所用的指针序列，先访问诊断文件名与输入文件相同的根，再访问其余根，两组内均保持原顺序。内建声明和系统头位置不算主文件位置。根的选择不改变语义查找、代码生成或链接次序。

遍历最多处理 16,384 个节点，保留至多 256 个函数实体和 512 个直接调用。跳过根、遍历不完整或行数超限都会使 `work.truncated` 为真。这时 `definitionFacts.complete` 为假，原有的 `observation-budget` 原因保留，定义、重载集和调用三张表均为空。只有这条回退路径会输出 `primarySample`。观察成功的小程序和因为函数体结构不受支持而回退的小程序都没有这个字段。

| 字段 | 读法 |
| --- | --- |
| `schema`、`scope` | `cxc.native-primary-sample.v1`、`presumed-main-file` |
| `complete`、`reusable` | 恒为 `false` |
| `rootCount`、`skippedRoots`、`primaryRoots` | 全部根数、跳过的前缀根数、保留范围中主文件根数 |
| `nodeLimit`、`rowLimit` | 遍历未完成、函数或调用行超限。还需单独看 `skippedRoots` |
| `functionSites` | 函数首次保留的绑定位置，含 `line`、`column`、`entity` |
| `callSites` | 直接调用表达式的位置，含 `line`、`column`、`selectedEntity` |

行列从 1 开始。两个实体字段仅在本份报告中关联 `entities[].id`。调用指向的函数可能在头文件中。目标不在保留的实体表里时，`selectedEntity` 为 `null`，仍可能成功编译和链接该调用。样本中缺少一个位置也无法排除该依赖。

## 单独复验

从 CXC 根目录使用已安装的 Linux x64 原生 SDK 和全新输出目录运行[定向回归](../../dev/tests/native_s40blood_primary_cli.py)。

```sh
python3 -B dev/tests/native_s40blood_primary_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$WORK/primary"
```

若需要在隔离环境执行，追加 `--runner "$RUNNER"`。运行器须按原绝对路径提供 SDK 和工作目录，并把命令传给指定的驱动和生成的程序。脚本请求 C++29、CPU 和普通 Native，保留输入源码、调用参数与退出状态、目标文件、依赖、诊断和观察报告。两组运行用例还保留链接收据和可执行文件。

| 场景 | 必须满足的检查 |
| --- | --- |
| 头文件中 261 个函数定义和一个外部声明 | 256 个实体中先保留主文件的两个函数。三个调用分别指向主文件函数、头文件函数和表外目标。另一翻译单元提供表外目标，链接运行返回 42 |
| 主文件经 `#line` 重映射 | 主函数及三个调用显示在逻辑行 701。映射到 `generated.cpp` 的函数和调用不进入主文件位置表 |
| 16,412 个空声明隔开首尾定义 | 只保留末尾 16,384 个根，开头定义缺席。调用该定义的程序仍返回 42 |
| 同一目标的 513 个直接调用 | 只记录前 512 个位置，明确报告行数超限 |
| 同一标量函数从头文件移入主文件 | 两份报告的局部实体顺序改变。核实每个绑定并去掉局部 ID 后，定义、接口、实现、重载集和调用记录相同 |
| 未支持的函数体与未声明的调用 | 前者按 `unsupported-body` 回退。后者即使包含拥挤的头文件也必须在语义阶段拒绝，不生成对象或影响报告 |

## 候选 13 实测

使用 nativeblood13 第二代 Linux x64 驱动（SHA-256 为 `caf02fe41a4e42cd0defef3ceeceb2d61ae1ae7d9e7a2504d8affaa833e8baf8`）单路运行，8 个源文件编译通过，2 个程序均经 cxclinker 链接并返回 42。另一个源文件在第 2 行第 21 列以 `undeclared function name` 拒绝。7 份接受的影响报告中仅以下 4 份出现样本。

| 输入 | 根总数 | 跳过的根 | 访问节点 | 保留函数 | 保留直接调用 | 主文件函数位置 | 主文件调用位置 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `crowded.cpp` | 271 | 0 | 1,077 | 256 | 3 | 2 | 3 |
| `mapped.cpp` | 272 | 0 | 1,082 | 256 | 4 | 2 | 3 |
| `roots.cpp` | 16,421 | 37 | 16,384 | 1 | 0 | 1 | 0 |
| `many_calls.cpp` | 9 | 0 | 1,562 | 2 | 512 | 2 | 512 |

`crowded.cpp` 第 3 行第 21、37、47 列的 `selectedEntity` 分别是 1、3 和 `null`。第 47 列调用的 `remote` 由单独编译的 `provider.cpp` 提供。`roots.cpp` 仅观察到 `main` 的绑定，实际程序仍然使用了位于跳过前缀中的 `first`。这两个可执行的例子说明了用部分位置列表排除依赖的风险。
