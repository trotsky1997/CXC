# S40blood B1 · 头文件候选与命令宏

**只比较依赖文件会漏掉命令宏的变化。** 在这次普通 Native 实验中，基线和四种宏命令的依赖报告逐字节相同。实际调用分别选中 `choose(int)`、`choose(long int)` 或 `alternate(int)`，程序返回 41、42 或 43。编译前需要另行保留有序参数，编译后可用类型检查结果解释发生了哪些绑定变化。

## 复现

[测试脚本](../../dev/tests/native_s40blood_lookup_cli.py) 使用同一路径的源、对象和三份报告，逐次保存快照。每次都实际运行 `cxc -c`，同时指定 `--dependency-facts`、`--impact-facts` 和 `--diagnostic-facts`。每个成功对象都由 `cxclinker` 内链并实际执行。需要 Linux x86-64 安装和全新目录。跨架构时可追加 `--runner /path/to/launcher`，启动器须按原路径提供工作目录和只读 SDK。

```sh
python3 -B dev/tests/native_s40blood_lookup_cli.py \
  --compiler /path/to/sdk/bin/cxc --directory /tmp/cxc-lookup
python3 -B dev/tests/native_s40blood_lookup_cli.py \
  --directory /tmp/cxc-lookup --verify-only
```

目录中的 `driver.json` 记录驱动路径、摘要和工作目录，每个 `*-compile.json` 保存实际参数、退出码和输出。各编辑子目录保存当时的源和可用头、输入身份、报告和对象。第二条命令只读这些快照和链接运行记录，重算 `lookup.json` 中的观测结果并比对。历史设备号和 inode 来自采集时的记录，复核时用副本重算内容摘要。离线复核无法重新证明原物理文件身份。

## 编辑序列

同一处 `TARGET(TOKEN) + OFFSET` 的默认目标是 `choose`。两个重载分别接收 `int` 和 `long`，`alternate` 只有一个 `int` 版本。两个用户搜索目录默认为 `early`、`late`，后者有提供 `40` 的 `b1_choice.hpp`。额外的 `__has_include(<b1_presence.hpp>)` 控制偏移量。每个情形以这些默认输入为准，表中列出差异。

| 编辑 | 实际输入与观察 | 程序返回值或拒绝 |
| --- | --- | --- |
| `base` | 先记录 `early` 下同名头未打开，再打开 `late` 中的头 | 41 |
| `same-name` | 在 `early` 增加内容相同的头，输入路径改变，原来的头未再查找 | 41 |
| `shadow` | 把前一个头的宏改为 `40L`，两个重载仍在候选集中 | 42 |
| `reverse` | 保持两个头不变，只调换两个 `-I` 的顺序 | 41 |
| `remove` | 恢复原顺序，删除前一个头，重新出现未打开的候选记录 | 41 |
| `define` | `-DTOKEN=40L` 改变实参类型与绑定 | 42 |
| `cancel`、`redefine` | `-DTOKEN=40L -UTOKEN`，随后颠倒二者顺序 | 41、42 |
| `callee` | `-DTARGET=alternate` 将查找范围改为另一个函数族 | 43 |
| `edition` | 改用 C++23，两份报告的 `cxxEdition` 从 29 变为 23 | 41 |
| `present`、`probe-edit` | 增加可探测头，再单改其中的注释。该头含 `#error`，探测成功会把它列入输入，未执行头内指令 | 51、51 |
| `volatile` | 增加 `static_assert(sizeof(__TIME__) == 9)`。时间宏使依赖报告标记不可缓存，顶层声明使定义观察回退 | 41 |
| `position` | 在开头增加一行注释、一行空白并在函数前缩进四格，宏调用点从第 16 行第 25 列移到第 18 行第 29 列 | 41 |
| `missing-call` | 保留位置改动，加 `-DTARGET=missing_candidate` | 语义拒绝，第 18 行第 29 字节列 |
| `missing-header` | 保留位置改动，恢复默认宏，删除必需头 | 预处理拒绝，第 3 行第 2 字节列 |
| `repair` | 重建后一个头并恢复基线源码，影响报告与对象恢复为基线值 | 41 |

## 如何使用这些证据

- [头文件查找](../../dev/src/preprocess/preprocessor_directives.cpp) 在打开候选时记录结果。[依赖报告](../../dev/src/preprocess/source/tu_dependency_facts.cpp) 的 `includeProbes` 按首次观察的路径去重，`opened=false` 表示当时未打开。复用前需要重新核对先前未打开的候选，出现新文件可能遮蔽旧头。找到目标就停止的查找没有观察后续目录。路径未打开也不能单独证明具体的操作系统错误原因。
- `inputs` 记录输入路径、设备、inode、长度和 SHA-256。仅用于存在性探测的头也进入其中。编辑该头时，依赖摘要改变而对象保持相同，此处按输入变化扩大检查是保守的。删除后重建同内容的头可能改变 inode，恢复时重新读取当前身份。
- `lookup.json` 的 `invocationSha256` 由脚本根据驱动记录和有序 CXC 参数计算。它区分搜索顺序、宏定义与撤销顺序、语言版本和目标参数。该字段仅用于本实验的命令比较。实际复用仍需绑定工具链、SDK 内容和相关环境，核验完整且可缓存的依赖。现有报告没有给出完整的逐宏展开来源或预处理条件依赖图，无法据此排除未被发现的宏影响。
- [定义和调用观察](01A-s40blood-definition-facts.md) 在本例中给出稳定调用位置标识 `::dispatch()#return.lhs`。比较 `argumentTypes`、`lookup`、`candidates` 和 `callee`，可以区分改变实参类型、函数族和只改变偏移量。五个函数接口保持相同，影响行为的编辑只改变 `dispatch` 的实现摘要。位置移动保留了调用绑定和对象字节，不能用行列代替绑定身份。`declarationObservations.reusable` 始终为假。观察缺失、截断或 `definitionFacts.complete=false` 时应扩大到翻译单元。
- 失败时读取当次退出码和新诊断。两个拒绝均返回 1，诊断分别为 `undeclared function name` 和 `include file not found`。输出路径上仍保留上次成功的对象、依赖报告和影响报告，三者逐字节未变。脚本把它们记为 `retainedFrom=position`，两次失败均未链接或执行。这项试验验证 CXC 编译动作的发布行为，未测量 CX 缓存命中或定义级复用收益。

本次使用 `nativeblood9` 第二代安装，在 Linux aarch64 虚拟机中用 Ubuntu 26.04 linux/amd64 容器串行执行，禁网、只读挂载 SDK。17 次编译包含 15 次实际链接运行和 2 次预期拒绝。驱动 SHA-256 为 `9364dfc71d21e82a9f8ef6e084a53808f0af3d8d5a34b1a3c76e3563ff61b7d3`，本次 `lookup.json` 的 SHA-256 为 `e4f9967a50caa48fe684036f170136b81853bf16bfbe6ce2b4bfc5ca8b53693c`。路径与文件身份随工作区而变。
