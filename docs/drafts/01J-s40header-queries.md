# H2.1 · 普通模块的查询与实际结果

未导出的函数也可能决定消费者生成的机器码。这里给 CXC 的普通模块单次编译增加 `--module-query-facts=FILE`。它保存这次语义分析的查找结果、直接调用、可见的导出关系和已发生的常量求值。使用者可以从消费者中的 `folded` 追到 `answer()`，再追到提供者中未导出的 `hidden()`。

开关默认关闭。它不改变 `CXOBMI01` 编码、普通模块收据和已有缓存规则。每次仍重新预处理、检查导入的 BMI 并完成正常编译。所有记录都带有 `complete: false` 和 `reusable: false`。只凭此记录不得跳过任何动作。

## 使用

在支持普通模块的 Linux x86-64 安装中，沿用 C++20 及以后版本的单次 `--module-ordinary` 命令。以下例子使用已存在的 `sample.cppm` 和 `use.cpp`，消费者直接写 `import sample;`。输出放在同一新目录，保留输入事实以核对实际使用的源和 BMI。

```sh
set -- "$SDK/bin/cxc" --backend=native --target=linux --compile-device=cpu \
  -std=c++29 --sysroot="$SDK/sysroot" --sdk-component=freestanding-runtime \
  -ffreestanding -nostdinc -nostdinc++ --module-ordinary
"$@" --module-provider=sample --module-bmi=sample.bmi --module-facts=sample.module.json \
  --dependency-facts=sample.deps.json --module-query-facts=sample.query.json \
  -c sample.cppm -o sample.o
"$@" --module-import=sample=sample.bmi --module-import-facts=use.imports.json \
  --dependency-facts=use.deps.json --module-query-facts=use.query.json \
  -c use.cpp -o use.o
```

查询输出必须单独指定一次，路径不能是 `-`、普通输入、导入的 BMI 或其他输出，也不能与它们指向同一文件。普通模块检查通过时先写入临时文件。只有对象、模块及各项报告全部成功，驱动才一起提交。失败时旧文件可能仍在，读取方必须检查本次进程退出状态。Strict、批量模式、仅语法检查和普通非模块动作都不接受该选项。

## 读懂记录

根格式是 `cxc.native-ordinary-queries.v1`，记录 Linux x64 目标、C++ 版本与异常模式。编号仅用于**同一次动作内部**的连接，不可拿另一个报告中的同号实体直接比较。

| 字段 | 观测内容 | 使用边界 |
| --- | --- | --- |
| `units` | 按实际分析顺序列出输入模块、源路径、现有模块摘要和有序直接导入边。边上保留 `reexport` | 消费者的模块名为空。编号从 1 开始。`tokenDigest` 复用既有源映像与词元组合摘要，不能替代文件清单、工具身份与命令 |
| `lookups` | 限定及非限定名称查找返回时立即复制名称、作用域号、筛选条件、声明序上限、命中、歧义、首个绑定和可见函数链 | `unit` 是分析游标所在单元，可能含编译器预声明。游标越过最后单元时为 `null`。没有查找点行列。函数链反映当时的名称查找，后续还可能有参数相关查找、约束筛选和重载决议 |
| `calls` | 在已经完成语义检查的语法树中读取直接调用。`selected` 指向所选函数，`arguments` 是书写的参数数，`virtual` 标出虚派发 | `root` 是命名空间或语言链接块中的词法声明，限函数和单声明符对象。嵌套类或 lambda 中的调用不能据此推断实际调用者。位置来自编译器推定的文件、行、列，可能受 `#line` 影响 |
| `entities` | 用 `id` 关联名称、实体种类、首次记录的声明单元、导出此实体的所有单元和首次导出的名字与类型 | `firstUnit` 可以缺失。`exportedBy` 为空只表示这次已有接口中未列该实体，无法排除它经常量、内联或模板传递给消费者 |
| `work` | 经过旁路的查找总次数、声明及语法遍历节点数、各个预算标志 | `truncated` 为真时不得将已记录的前缀作为完整集合。未截断也不保证覆盖所有语言语义 |

`filter` 对应 `sema::LookupFilter` 的 0 普通、1 详述类型、2 名称前缀、3 命名空间。`entities[].kind` 是当前 `sema::EntityKind` 的数值。`scope`、`ordinalLimit`、`bindingOrdinal` 只描述本次图的局部状态。`lookup.binding` 与 `calls.selected` 语义不同，不能把重载集合中的首个绑定视作选中者，也不能把两个数组按相邻位置强行配对。

`calls[].constant` 来自常量解释器对具体标量调用的现成见证。保存成功的 `int`、`unsigned int`、`bool` 结果。多次观察到不同结果时写 `stable: false`，没有见证时写 `null`。调用见证不能证明同一表达式每次运行都会产生该值。变量上的 `constant` 读取语义图已保存的基础类型整数常量。位串均以十进制字符串给出，遵循编译器的 64 位存储表示。

`calls[].defaults` 对有限的普通非成员函数按实际书写参数数和已选择函数的默认实参表，列出省略的参数位置，从 0 开始。参数表长度超过 64、成员函数、模板形式或变长参数等可能返回 `null`。能确定的整数文字另给出 `integerBits`。任意默认实参表达式的完整依赖还需要后续记录。

每次最多保留 16,384 次查找、65,536 个查找候选、16,384 个实体和 8,192 个直接调用。遇到候选上限会丢弃放不下的整行查找。遍历至多 262,144 个节点，命名空间与链接块递归深度限制为 64。动态文本值每项上限 4,096 字节，合计 2 MiB，超额项记为 `null`。该预算不包含 JSON 结构、数字、转义后的增量字节和固定枚举名。

## Linux 回归与离线重读

从 CXC 根目录运行。首次执行需要全新的测试目录。若编译器及 Linux 目标程序需同一隔离启动器，可为第一条命令加 `--runner /path/to/runner`。

```sh
python3 -B dev/tests/native_s40header_queries_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$WORK/queries"
python3 -B dev/tests/native_s40header_queries_replay.py --directory "$WORK/queries"
```

第一条会真实编译、链接、运行。第二条仅核对这套回归保留的文件，检查依赖和诊断、依据模块收据与查询单元重编码 BMI、检查调用、对象变化、链接证明和记录的程序退出值。夹具在同一路径改写 `sample.cppm`，因此旧输入由测试文字还原，再与三份相应依赖清单逐一核对。离线重读只能检查这些记录的相互一致性，不能代替可信采集和重新执行。

Linux x86-64 开发驱动的实测结果如下。

| 检查项 | 结果 |
| --- | --- |
| 未导出函数的返回值 41 → 42 | 提供者及再导出者的导出列表、456 字节对象均保持相同。两份 BMI 都改变。808 字节消费者对象内容改变。两个可执行文件分别返回 41、42 |
| 再导出者 `facade` | `answer` 和两个 `pick` 重载均由第 1、2 单元导出。`hidden` 属于第 1 单元，未被任何单元导出。两跳调用均保留相应的 41 或 42 常量见证 |
| 两次消费者分析 | 每次 50 次查找、1 次未命中、5 次直接调用。普通查找找不到 `via_adl`，参数相关查找使调用成功。两个 `pick` 均看到两个候选，分别选择不同重载，只有单实参调用记录默认值 3 |
| 关闭开关的提供者对照 | 同源对象和 BMI 逐字节相同 |
| 拒绝路径 | 过期 BMI、强定义、输出别名指向导入 BMI 或提供者源、重复选项、非普通模块共 6 项。旧查询保留，失败动作没有发布新的查询 |
| 查找预算 | 16,630 次查找只保留 16,384 行，显式报告截断，正常对象照常生成 |

## 关闭开关的成本检查

在 macOS arm64 本机，以 Apple Clang 21.0.0 构建两份维护编译器。二者均使用 `-std=gnu++23 -O0 -fno-strict-aliasing`，单独以 `-O3` 编译实际查找所在的 `lookup.cpp`。输入是 CXC 的两份生产源，先用同一套已安装的 S40blood 头和 Clang 的 `--target=x86_64-linux-gnu -std=c++2c -ffreestanding -E -P` 冻结为 813,989 与 1,349,448 字节的文本。正式计时运行 CXC 的 `--stats-header`，普通 C++29 CPU 分析与编译分开，不传模块选项。该实验不覆盖完整 Linux 编译器自举、系统头发现以及启用查询后的开销。

每组先用同一旧二进制的两份副本做 2 轮 A/A，再进行 5 轮 ABBA。共 112 个进程。每个输入对应的分析报告、目标对象逐字节相同。表内是同组两次新版用时之和除以两次旧版用时之和的中位数，动作时间取 `action_ns`，语义阶段取 `semantic_ns`。

| 输入 | 动作 | A/A 动作比 | 新旧动作比 | 新旧语义比 |
| --- | --- | ---: | ---: | ---: |
| `analyzer_calls.cpp` | 分析 | 1.0034 | 0.9358 | 0.8411 |
| `analyzer_calls.cpp` | 编译 | 0.9661 | 0.9610 | 0.8729 |
| `native_strict_scope.cpp` | 分析 | 1.0143 | 0.9320 | 0.8607 |
| `native_strict_scope.cpp` | 编译 | 1.0010 | 0.9630 | 0.8319 |

关闭时两种名称查找只在返回处检查一个空指针，不分配查询日志、遍历语法树或写查询文件。此次主机上的 `NameLookup` 从 912 增至 920 字节，内含该对象的 `SemanticGraph` 从 4,904 增至 4,912 字节。普通模块分析对象增加 8 字节。样本中未观察到耗时回退，二进制布局、机器负载和个别计时波动可能影响比值，不能把这些数值归因于查询开关带来的提速。

## 仍需验证

[路线图 H2.1](../milestones/stage-40header-header-scalability.md) 还要求完整的实际读集、编译上下文匹配以及有效重验证。这里只截取 `NameLookup::unqualified` 与 `qualified` 的返回结果和有限的语义树事实，尚未完整覆盖成员专用查询、ADL 候选、可行性淘汰、模板定义与实例化上下文、约束、布局及内联体等依赖。没有生成跨动作稳定实体标识，也没有实现缓存准入程序。缺失、截断、损坏、无法解释的变化和输入身份不符仍须走原有重算路径。
