# S40blood B7 · 第二代 SDK 的新增测试

首次在 nativeblood10 的 Linux x64 第二代 SDK 上执行了 16 组新增测试。**80 次编译成功，20 次按预期拒绝，46 次内链成功，51 次目标执行的退出状态符合预期。** 测试使用第二代安装的 `cxc` 和 SDK 头。原 S40 的十组 G6 产品测试未重复执行，已在第二代运行的头文件查找实验也未计入。后续 nativeblood12 对字面量位置的专项结果单独列在文末。

## 测试范围

| 样本 | 组数 | 编译成功 | 预期拒绝 | 内链 | 目标执行 |
| --- | ---: | ---: | ---: | ---: | ---: |
| B0 新增的 any、协程 promise、计数迭代器、GPUI 所有权、流异常、x87 字符串 | 6 | 14 | 6 | 12 | 16 |
| 模块别名、内建函数、重放 | 3 | 8 | 9 | 3 | 4 |
| 扩展库、工作线程、文件、容器、分配与特性宏 | 1 | 7 | 3 | 7 | 7 |
| 暂借值、所有者、下标与枚举观察 | 3 | 11 | 0 | 5 | 5 |
| 声明、定义、重载和调用绑定 | 2 | 39 | 2 | 18 | 18 |
| P1689 导入类型扫描单元 | 1 | 1 | 0 | 1 | 1 |

目标执行包括一次禁用异常时的预期终止、四次迭代器越界陷阱和一次断言陷阱。借用和边界观察使用普通模式，脚本检查报告中的问题及其源码位置，危险输入仅参与编译。GPUI 数学样本显式提供目标平台的 libm 与 libc，检查未定义的数学符号和动态库读回摘要。UTF-8 所有权样本使用所选静态运行库。

检查旧输入时确认，支持 `long double` 后，原先的 `std::to_string(1.5L)` 已属可调用形式。B0 的[歧义负例](../../dev/tests/fixtures/native_string_integer/unsupported.cpp) 同时提供到 `double` 和 `long double` 的转换。当前 [x87 测试](../../dev/tests/native_s40_x87_string_cli.py) 在 C++23 和 C++29 下各校验 190 个按精确十进制区间计算的表示，并分别确认歧义调用被拒绝。

## 修正 P1689 的旧断言

[原单元](../../dev/tests/native_p1689_imported_types_unit.cpp) 对合法输入同时核验返回值、导入数量和模块名。普通消费者可以在两个声明之间再次导入模块。第九个输入在普通消费者中写了 `export import second;`，[解析器](../../dev/src/syntax/parser.cpp) 在检查可导出范围时抛出 `syntax::ParseError`，旧断言只处理布尔返回值，未捕获异常使进程退出 134。

本轮保留 11 个输入及原有有效导入断言。第九例现在还要求捕获指定异常，且消息严格等于 `import or export is outside the permitted module prefix`。若只返回 `false` 或消息改变，新增断言仍会失败。修正后程序返回 0，后续的分区导入和私有片段负例也得到执行。

测试使用 `-UNDEBUG`，由第二代驱动编译单元并执行内链。链接还使用了自举第二代生成时由第一代驱动编出的 61 个真实前端对象，包括词法、预处理、模块语法、源位置和内存支持。脚本从已接受的收据中选择这些对象，核验生产者、对象内容、原始链接输入和当前源码摘要。这里只新增一次单元编译。已保留旧失败记录，以及打印出第九个输入和解析异常后原样重抛的诊断结果。通过的修正副本和仓库单元的 SHA-256 均为 `8d318eefb86605d2ce2b9e4271516044b988d4c48593c6f1c8714f9c04e3ccf1`。

## 复现和复核

[集合脚本](../../dev/tests/native_s40blood_selected_cli.py) 需要匹配的 CXC 源码、已接受的 `cxc.native-self-bootstrap.v2` 收据、两代完整安装及其原始对象、Linux 的 `readelf` 和目标架构动态库。在 Linux x86-64 上指定全新目录。

```sh
python3 -B dev/tests/native_s40blood_selected_cli.py \
  --receipt /path/to/bootstrap/receipt.json --directory /tmp/cxc-selected \
  --libm /path/to/x86_64-linux-gnu/libm.so.6 \
  --libc /path/to/x86_64-linux-gnu/libc.so.6
```

跨架构执行时追加 `--runner /path/to/launcher`，提供原路径的源码、工作目录、第二代对象、SDK 和动态库。用相同参数追加 `--verify-only` 可在原工作区复核 `selected.json`、动作记录、诊断、对象、链接证明和目标退出码。更换物理路径或只保留汇总文件不足以执行该复核。各专项脚本负责验证具体行为，复核模式不会重跑程序。

本次在 Linux arm64 虚拟机中使用 Ubuntu 26.04 linux/amd64 容器和 Rosetta，禁网，分批运行。计数迭代器和内建函数两组的陷阱程序直接作为容器主进程时超时。将程序放在容器内的子进程执行后，仅重试这两组，五项陷阱均得到 132，断言消息也匹配。上表只计通过的记录，排除排障动作和旧失败。集合脚本在各专项执行后按原始记录汇总并完成只读复核。

本次第二代驱动 SHA-256 为 `295d2eb111b48bb07a4d07dc06809d839f76c60a3ce5968d78c577315fdf9fb0`，`selected.json` 的 SHA-256 为 `f4968bbfd13172de5f88c8d0876f88b4c7eff69742338288a68d762f527b7e58`。这些数字仅覆盖表中的专项，未扩大到 Strict 或整套仓库回归。

## 第二代集成后的字面量位置复验

分词器修复进入 nativeblood12。两代各完成 719 个动作，第二代驱动 SHA-256 为 `070b27b641bc8945980ecb81e41854ef0c07f10eb1c225b6c0210ed563e49243`。本次只收集下列 7 组。`selected.json` 的 SHA-256 为 `f38c6cf97810763bd8f36b936c16bfa211b1c74ac2ed7494bd25840b31b059a3`。

| 范围 | 组数 | 编译成功 | 预期拒绝 | 内链 | 目标执行 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 模块别名、内建函数、重放 | 3 | 8 | 9 | 3 | 4 |
| 暂借值、所有者、下标与枚举观察 | 3 | 11 | 0 | 5 | 5 |
| 字符串起点、拼接和自定义字面量后缀 | 1 | 1 | 0 | 1 | 1 |
| 合计 | 7 | 20 | 9 | 9 | 10 |

[新增单元](../../dev/tests/native_s40blood_literal_positions_unit.cpp) 直接链接本轮第二代收据核验过的 61 个原始前端对象，使用与原 P1689 单元相同的对象集合和顺序。它检查 8 组共 29 个令牌以及每组的文件结尾，退出 0。集成前的单对象对照见[模块依赖观察](01I-s40blood-bmi-observations.md)。

别名和内建函数模块直接包含 `extern "C++"`。按各自工作区路径重建对应的四份 BMI，字节完全匹配。别名样本的两个字面量起点从 33、341 变为 27、335，内建函数样本从 33、159 变为 27、153。两份提供方的源码和令牌拼写分别保持相同。重放组验证拼写相同但头文件位置不同仍触发拒绝。另三组为包含字符串初始化的借用和边界报告，检查来源与使用点的字节列。

对比 nativeblood10 的同六组记录，统一工作区和 SDK 路径后，28 份诊断及 11 份 `borrowFacts` 一致。8 份模块报告逐件核实实物长度后，其余字段一致。19 份对象中 18 份字节相同，8 份程序中 7 份相同。内建函数测试的 `client.o` 和 `bits.app` 包含不同的断言文件绝对路径，两次断言均指出 `client.cpp` 第 5 行，进程状态均为 132。五份 BMI 的路径也不同，不能把整个文件的变化都归因于坐标修复。

```sh
python3 -B dev/tests/native_s40blood_selected_cli.py \
  --receipt /path/to/bootstrap/receipt.json --directory /var/tmp/cxc-literals \
  --scope literal-positions
```

对这一专项追加 `--verify-only` 仍须保留 `--scope literal-positions`。跨架构执行与复核时保留同一 `--runner`。专项不需要 libm 或 libc。新版写入 `cxc.s40blood-selected.v2`，默认的 `full` 收集范围为原 16 组加新增单元，须提供上节中的动态库。本轮未在新驱动上重跑其余 10 组。旧版 `v1` 归档在匹配的旧源码与 SDK 下可用原参数和 `--verify-only` 只读复核，结果标为 `legacy-v1`。已确认旧归档不能通过显式 `full`，7 组专项也无法按默认或显式完整范围通过。

## 候选 13 的完整选择集

使用 N2 已安装驱动 `caf02fe41a4e42cd0defef3ceeceb2d61ae1ae7d9e7a2504d8affaa833e8baf8`。按 `--scope full` 运行 15 组和两个真实前端链接单测。共 81 次成功编译、20 次预期拒绝、47 次链接与 52 次目标执行。单测按原顺序使用 61 个 N2 前端对象。x87 分别在 C++23 和 C++29 下执行 190 项。

另跑[命名空间](01J-s40blood-namespace-observations.md)、[位置样本](01J-s40blood-primary.md)、[查找](01F-s40blood-lookup.md)和 [LowIR](01G-s40blood-lowered.md)，这些动作与上述合计分开统计。查找的 17 次编辑包含两个拒绝和 15 次运行。位置样本与命名空间分别验证两个程序返回 42。原始产品环境为 Linux x86-64，使用虚拟化和指令翻译。上述结果仅适用于选定的普通 Native 路径。
