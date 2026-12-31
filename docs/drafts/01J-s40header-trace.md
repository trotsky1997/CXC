# H1 · 普通 Native 前端的包含追踪

`--native-include-trace=PATH` 记录一次实际执行中按顺序发生的预处理事件。例如，一个头文件在两个目录中有硬链接，第二次打开时复用了第一份图像，但嵌套包含的相对查找应从第二个目录开始。追踪同时给出这两条路径、命中的物理身份和随后尝试的候选，能够区分它们。

该开关仅供观察。报告固定为 `reusable=false`，即使完整也不允许据此删除头、复用编译结果、略过检查或少跑测试。默认不安装记录器，不读取环境变量，不需要开启全局遥测。普通依赖报告仍由原写入器独立生成。

## 使用

从 CXC 根目录运行专项。`--directory` 应指向尚不存在且可创建硬链接的目录，`--compiler` 指向配有 Linux x86-64 sysroot 的 Native 驱动。若需隔离执行，可加 `--runner /path/to/runner`。

```sh
python3 -B dev/tests/native_s40header_trace_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$WORK/trace" --stress
```

普通单源 `-c` 可同时请求 `--dependency-facts=...`、`--diagnostic-facts=...` 和 `--impact-facts=...`。普通模块消费者也可记录实际执行的接口重读。单源 `-fsyntax-only` 可同时请求 `--native-analysis-facts=... -MD -MF ...`，其中分析报告携带检查阶段的诊断、输入和语义观察，无对象和降级后的 `loweredDefinitions`。这两个入口的输出路径均须各自独立。驱动在失败时不发布新追踪，保留上一份成功报告。失败诊断仍遵循原有诊断输出规则。读取旧目录中的文件前需核实本次退出状态。

## 格式与边界

顶层 `schema=cxc.native-include-trace.v1`，`scope=ordinary-preprocessor`。`source`、`object`、`cxxEdition` 标识当前动作，独立分析的 `object` 为 `null`。`eventCount` 等于 `events` 数组长度，`unitCount` 按实际预处理器实例计数。主文件、实际重读的模块接口各有独立的 `tu`、栈和计数。一个模块图节点未触发新的预处理器就不会产生独立实例。

`accepted` 标记编译或分析结果，`complete` 标记可观察范围是否完整。完整报告要求 `accepted=true`、`complete=true`、`truncated=false`、`reason=observed`，所有实例从 `start` 到达 `end` 且输入事实完整。接收方还应核对结构、数量与作用域。事件预算按整个动作共享，上限为 131072 条和 32 MiB 的序列化报告，后者预留 32 KiB 给外壳。先达到任一上限便在上一条完整事件后停止追加，报告 `truncated=true`、`complete=false`、`reason=event-budget`。前缀可能停在一次查找的中间，不能将未记录的候选判为缺失。

不满足 UTF-8、非空、无控制字符、至多 4096 字节要求的动态文本或顶层路径分别标为 `invalid-text`、`invalid-path`。无完整游标或输入快照时分别标为 `incomplete-cursors`、`incomplete-inputs`。前端写入器另可表示 `rejected`，驱动不在拒绝时发布它。依赖采集仍沿用自身的身份数、路径、内容和探测预算，独立分析报告要求输入完整。追踪上限约束的是序列化长度，不承诺相同的进程内存上限。

## 读事件

每条事件都有 `event`、`tu`、`frame` 和下表的累计量。读者按数组顺序、以 `tu` 分组维护栈。`frame` 是本实例的包含记录编号，两个实例可以使用相同编号。一次搜索从 `request` 开始，随后依次列出实际尝试的零到多个 `candidate`，并以 `result` 收尾。只记录执行到的查找，跳过的条件分支不会凭空产生边。

| 字段 | 计数范围 |
| --- | --- |
| `sourceTokens`、`sourceTokenBytes` | 本实例从输入端读入的预处理词元及其拼写长度之和，含指令和资源生成词元 |
| `expandedTokens`、`expandedBytes` | 本实例向下游实际返回的非 EOF 词元及其拼写长度之和 |
| `images`、`bufferBytes` | 本实例源文件管理器中图像个数及其缓冲区大小之和，包括合成输入，同一物理图像的重复使用不再次累计 |
| `probes` | 同一动作的依赖采集器累计查找次数，跨实例共享。输入已不完整时资源探测可能停止计数 |

以上都是事件发生时的快照。词元拼写长度、源缓冲区长度、磁盘文件原始字节数各有含义。宏前瞻或跨帧展开时，两个快照的差反映该时段处理的量，不能直接归因到某条源码行或推算 I/O 字节。

* `start` 将主文件压栈，`enter` 将合成文本压栈，例如命令行及预定义宏。普通文件仅由 `result.status=entered` 压栈，此时 `frame` 已切换为新帧并给出 `system`。`leave` 在离开非主帧前记录 `closedGuard`，`end` 标记主文件结束。`pragma-once` 记录当前有物理身份的文件被标记为只进入一次。
* 文件图像带 `path`、`firstPath`、`imageBytes`、`device`、`inode`、`rawBytes`、`sha256`。`path` 是当次实际使用的路径拼写，`firstPath` 是该图像第一次打开的路径。保留别名，不把 `..` 词法折叠后充当物理身份。物理文件按同一次观察的设备和 inode 对应原始字节数及摘要。合成文本无物理身份，相关值为 `null`。缺少原始快照时也不重读磁盘补齐。
* `request` 的 `op` 为 `include`、`has-include`、`embed` 或 `has-embed`。`owner` 给出当前包含路径，`line`、`column` 为该图像中的一基物理位置，无法定位时为 `null`。`#line` 的逻辑文件与行号仍供原有诊断使用。`name` 给出求得的操作数，`angle` 区分尖括号，`next` 标记包含和存在性探测的下一目录查找，`searchIndex` 表示当前帧从哪个搜索位置进入。`expanded` 标记是否走了操作数展开路径，`has-embed` 无此信息，填 `null`。相同操作数的重复请求都保留，不保存宏定义全文。
* `candidate` 给出 `path`、`index`、`group`、`status`、`pathCached`。搜索组为 `relative`、`quote`、`include`、`system`、`absolute`、`working` 或 `resource`，目录数组外的索引为 `-1`。`opened` 表示新增文件图像，包括从固定 SDK 图像加载，`cached` 表示命中已有物理图像，`failed` 表示候选未被选中，`available` 仅表示资源大小探测成功。`pathCached` 表示查找前已见此路径拼写，包括负缓存。别名第一次命中已存在的图像时可同时有 `cached` 和 `pathCached=false`。
* 文件 `result` 记录 `entered`、`once`、`guard`，存在性探测为 `present` 或 `absent`。跳过或仅探测成功时附带命中的图像，帧仍是调用方。资源命中为 `present`、`embedded` 或 `empty`，给出 `path`、`rawBytes`、`offset`、`selectedBytes` 及可得的物理身份和完整资源摘要。原始尺寸与选中字节数分列。前端还可观察 `unsupported`、`missing`、`depth-limit`，最终是否写出仍取决于驱动是否成功。

## 回归及读数

专项先在同一目录用开关关闭和开启两种方式编译。要求对象、诊断、影响报告逐字节相等，依赖报告仅允许输出对象路径不同。通过硬链接验证首次加载与命中别名，通过 `#undef` 后再包含验证保护宏状态，通过两次宏参数不同的 `#include BODY` 验证重复展开。另有 `#include_next`、`__has_include_next`、存在与缺失探测、非活动分支和 `#line`。链接运行必须返回 42。

独立分析要求事件数组与编译时一致，诊断一致，输入和探测一致，语义结果与编译报告在生成 LowIR 前的字段一致。缺头、语义错误、输出同名均须拒绝，已有追踪、对象、分析和 Make 依赖文件不得被替换。`__has_embed` 与 `#embed` 分别覆盖探测和选取一个字节。模块用例先生成普通模块接口，再编译导入者，检查两个游标分别开始和结束，头文件请求属于接口。`--stress` 用 44000 次重复包含核验截断后的合法 JSON 和明确的预算原因。

一次关闭全局遥测的本机前端对照中，生产样本 `support/cx/analyzer/phi_edge_query.cpp` 产生 5954 条事件，含 4754 次查找、149 份图像、233581 个输入词元和 218806 个输出词元。重复包含样本在 73681 条事件处截断，报告为 33521765 字节。目录路径长度会改变截断位置。该对照直接使用前端，五组输入的词元序列、诊断和可写出的输入事实均与关闭追踪时逐字节相同。它不衡量编译性能，也不覆盖整个自举过程。
