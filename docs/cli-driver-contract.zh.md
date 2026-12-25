# CXC CLI driver 详细合同（设计稿）
2026-12-25 · milestone/0.1.0-m1 · 衔接 [CLI redesign](cli-driver-redesign.zh.md)。本合同不表示新入口已实现；以下验收项未跑测不勾选。

## 1. 产品边界与命令路由
Cargo 与 rustc 分工是最重要的参照。CX 管项目发现、依赖、锁、安装、编译调度、构建缓存、test/run/watch；CXC 管单次可描述的预处理、编译、汇编、链接、编译器事实与解释器。标准构建系统无需 CX 就能执行 CXC。CXC 不读取项目清单，不隐式下载 SDK，不引入第二套 project build/run。

稳定入口：
```text
cxc DRIVER_ARG...
cxc emit KIND DRIVER_ARG...
cxc interpret INTERP_OR_DRIVER_ARG... [-- PROGRAM_ARG...]
cxc repl REPL_ARG...
cxc plan DRIVER_ARG...
cxc capabilities [--backend=ENGINE] [--target=TRIPLE] [--json]
cxc help [TOPIC]
cxc --version [--json]
```
主入口没有子命令时，默认预处理、编译、汇编、链接，与 GCC/Clang 一致。只编译、只检查、只预处理等不另设公开同义子命令；保留 -c/-fsyntax-only/-E/-S 等标准参数。独立链接走 `cxc foo.o bar.a -o app`。REPL 是已有独立组件；解释执行不等于机器码运行或完整 C++ runtime，CX run 运行实际构建出的程序。KIND 只能为 ast、types、semantics、editor-facts、lowir；新增 kind 需注册 capability 且定义主输出。

首 token 精确匹配子命令才路由；`./emit`、`./repl`、`-x c++ emit`、`-- emit` 都仍是 driver 输入路径。路径碰巧等于命令保留字时要求显式路径。无参只显示简明用途，带 help 不编译。各子命令提供 --help，并由同一 help metadata 生成示例、参数和互斥关系；不能只增加 banner。能力未实现的入口不得列为已支持。

## 2. Token grammar（必须先消费值，再处理旗标）
单次从 argv[1] 或已识别命令后的索引向前扫描，保留 token 及 origin index。每个选项记录 spelling、arity、允许 form、作用域、是否重复、是否转发、阶段、引擎约束。当前 takes_value 表含 -o/-I/-D/-U/-L/-l/-include/-isystem/-Xlinker/-Xassembler/-Xpreprocessor/-MF/-MT/-MQ/-x/-target/-T 等；扩展表先覆盖已有数据，不自行重写 unknown backend flags。分流如下：

| 输入 | 唯一归属 |
|---|---|
| `-o --json` / `-Xlinker --json` | 后一 token 是值；绝非 CXC JSON 开关 |
| `-DNAME=-c`、`-Iinclude`、`--sysroot=/sdk` | 合并值，不重扫内部内容 |
| `-Wl,--start-group,-lfoo,--end-group` | 不拆成 CXC flags、不重排、不排序库 |
| `--backend native` / `--backend=native` | CXC scalar；缺失/空值报错 |
| `-x c++ -` | stdin 和显式语言；不得推断为项目 |
| `-x none foo.c` | 恢复按后缀推断，语言状态作用于随后输入，不全局抹平 |
| driver 的 `--` | options 终止；后续字面输入，保留顺序；对既有 opaque 处理不得凭空声称已识别 facts |
| interpret 的 `--` | program argv 终止 compiler flags；后续包括空串、前导 - 和第二个 -- 原样进入 argv |
| `@args.rsp` | 后端原样处理，保持原 driver no_defaults 语义；安全模式尚不支持 opaque response-file 时拒绝，不能猜测内容 |
| 未知普通 compiler flags | 原样顺序送选定后端，由其诊断；未知 CXC 模式名、专属 enum、缺值在 driver 拒绝 |

每个 token 最多拥有一个语义角色。重写只作用于实际选项，不作用于字符串值。对 -l/-L/-Wl/-Xlinker/-D/-U 等保持互相相对顺序；构造 SDK 默认参数不得改变用户指定目标、输出、库组/搜索路径语义。普通 legacy driver 中重复后端 scalar 先保持历史解析；新 CXC 专有选项冲突值拒绝，同值可幂等。标准 -O0 -O2 等重复行为仍由后端决定。

## 3. 旧到新映射（旧接口继续可用）
| 现行入口 | 首选表达 | 迁移限制 |
|---|---|---|
| `--emit-ast` 等五个 emit switches | `emit ast` 等 | 原有输出格式、默认 stdout、-o 语义不变 |
| `--emit-compile-facts=F` | `--compile-facts F` | 同阶段 sidecar、原 cxc.lowir-facts.v1 schema |
| `--emit-link-facts=F` | `--link-facts F` | 原 ELF linker facts；非适用链接报错 |
| `--print-plan`、`--print-config`、`--plan` | `plan` | 原行式 argv/text 和 cxc.driver.v1 JSON 均保留 |
| `--interpret`、`--mode=interpret`、`--execution-mode=interpret` | `interpret` | 同一真实解释器，原 JSON 格式与状态 |
| `--mode=compile`、`--execution-mode=compile` | driver default | 不替换已有 flag |
| `--interpret-entry=F`、`--interpret-arg=K:V` | `interpret --entry F --arg K:V` | typed args 可重复；非 main argv |
| `--interpret-argv --interpret-program-arg=A` | `interpret SOURCE -- A` | --argv 可显式指定空 argv 尾部；argv[0] 默认原 source basename / stdin 的 <stdin> |
| `--interpret-program-name=N` | `interpret --program-name N -- ...` | argv[0] override 保持一次，非 typed 调用 |
| `--interpret-max-{steps,depth,memory,objects,output,input}=N` | `interpret --max-{steps,depth,memory,objects,output,input} N` | 保留边界检查/有限预算，不默认放宽 |
| `--strict`、`--verified`、`-fcx-safety=legacy` | `--safety=strict|verified|legacy` | 原快捷 flag 保留；portable 正交 |
| `-fcx-portable`、`-fcx-safety-report=F` | `--portable`、`--safety-report=F` | 原隐式 strict、例外规则保留 |
| `--backend=gnu` | `--backend=gcc` | 保留 alias，文档只推荐 gcc |
| `--std=c++23` / `--std c++23` | `-std=c++23` | 原有接受形式保留 |
| `--internal-link` | `--linker=cxclinker` | 真实 native linker 能力 |
| `repl --jsonl --script FILE` | 不变 | 继续独立组件；保留已支持 --eval 等已有选项 |

旧入口不向 stdout 添加迁移提示，否则破坏 shell、IDE、JSON 消费；M1/M2 同时保持兼容，新 CX 优先 capability 协商而非解析人读 help 或假定统一发布版本。P0 先将新路由规范化成原 argv，P1 再逐步迁移至单一 typed Request；不要在 alias 层复制语义判定。

## 4. 阶段与冲突矩阵
内部 Action 至少区分 compile+link / preprocess / dependency-query / assembly / object / syntax-check / emit(KIND) / interpret / repl / plan(query) / capabilities / version/help。链接选项与 compile-only 兼容旧行为；不要因内部枚举而粗暴拒绝 GCC 历史合法组合（如 -c -MD）。

| 组合 | 新入口规则 |
|---|---|
| emit 类型多个，或 emit 与 -c/-S/-E/-fsyntax-only 等主输出阶段混用 | 拒绝；单主产物 |
| emit editor-facts 与传统 -o FILE | 同一主产物路径，-o - 保留已有 stdout 行为 |
| object/assembly/syntax-check + compile-facts | 仅后端确实支持该阶段时成功，不因 sidecar 默默改编译阶段 |
| -E + compile-facts / -c + link-facts | 拒绝：对应分析/链接阶段不存在 |
| interpret + compile-/link-facts，或正常编译主产物开关 | 拒绝；现有解释执行要求 native lowering |
| interpret typed --arg 与 -- / --argv | 拒绝混用 |
| interpret 本身多个输入或无输入，REPL 不可用 | 明确诊断，不转为普通编译 |
| plan + 任何实际编译动作 | 仅生成该动作计划，不编译、不生成 sidecar、不执行代码 |
| plan + interpret | 仅展示解释模式请求；修复当前 run() 在 plan 前先 routing interpret 的行为（不得执行） |
| help/version 与执行类请求混用 | 查询不执行；新入口中的相互不一致查询给出诊断；旧合法 help/version 查询保持 |
| 明选 backend 不支持所需阶段、目标或安全模式 | 非零退出，不静默更换 |
| 主输出和任一 sidecar 同路径 | 拒绝，避免覆盖；不同事实 sidecar 也不能共用路径 |

## 5. SDK、目标、后端、设备、运行库如何决议
决议不是一个串行覆盖 flag 的字符串拼接；先形成所需语言、阶段、ABI、政策约束，再从实际已安装能力中找可行实现。

1. SDK 由本次执行的 CXC 路径决定。现行 choose()：native 用 self；hosted 先找同 SDK 的 ../lib/cxc/gcc/bin/g++，否则相邻 g++。不凭 cwd 项目或 PATH 随意找另一套。CX 先通过其工具链层选择 SDK，再调用其 CXC；CXC 不自动安装。Linux relocated SDK 在当前特定布局下推导 --sysroot；显式 --sysroot/-isysroot 优先，不重复隐式注入；缺少 SDK 必需资源时错误。这里暂不增加未经实现的 --sdk。
2. target 取显式 --target/-target（实际后端支持形式，不跨后端假装可用），否则已选 SDK host 默认。显式 requested triple 与 resolved effective triple 分开；不支持未知 triple 报错。目标控制产物 ISA、OS、ABI；与主机工作设备分离。
3. backend 默认 auto：现行 hosted build 通常选 gcc，native 请求（如 interpret、emit、wasm target、internal linker）或无 hosted 时选 native；明选不兼容报告。保留 strict/verified 当前 require hosted C++、experimental feature 当前 require hosted 的约束。auto 不承诺未来永远选同一引擎，但 M1 不因 CLI 改名偷偷改变正常选择。
4. compile-device 默认按 SDK 当前实际默认（CPU）；显式 cpu/gpu/auto 只影响已接通的编译阶段。明选 GPU 不支持、未构建或环境不可用，应明确失败（不得把 CPU 降级说成 GPU）。auto 允许回退且说明具体阶段和原因；plan 仅描述选择，actual report 才能称执行过。
5. runtime=auto/static/shared/freestanding 保留；目前非 auto 需要 hosted；auto 在 eligible C++ executables 注入 -static-libstdc++（Windows 还可能 -static-libgcc 和 winpthread），非链接阶段、-shared、-nostdlib/-nodefaultlibs、foreign sysroot 等保持原 suppress 逻辑。显式 shared 与 -static/-static-pie/-static-libstdc++ 冲突。freestanding 按当前 SDK 注入特定 headers、-ffreestanding、-nostdlib、-fno-exceptions/-fno-rtti 等，不能仅凭 flag 宣称无所有宿主依赖。未来才拆 runtime profile（hosted/freestanding）和链接策略（auto/static/shared），需先完成两轴正反例。
6. std 显式值优先；现行普通 C++ 默认 c++23、experimental 默认 c++29（working draft）、解释 .c 默认 c23；response-file 保持当前默认注入限制。Strict/Verified 不是语言标准。portable/report 若 safety 未指定启动 strict；与显式 legacy 互斥；strict 与 verified 互斥。保持当前禁用不安全 override 及 opaque response files 的规则。禁止通过别名改变、绕开或假称完成安全检查。

plan/capabilities 应显示 requested、selected、reason、origin（explicit/sdk-default/action-requirement）和可比较的 ABI；能力静态支持、设备现场是否可用、实际执行观察分开，并标识 unknown/unavailable。不得以 plan 推断执行成功，不从编译设备推断产物 GPU 执行能力。

## 6. 输出及退出状态
- 普通 driver：已有 stdout 编译产物与 stderr 诊断，新 UI 不加进 stdout。使用 backend 原始退出状态；driver usage/组合错误现行是 2。未来机器模式区分 invocation failure 与编译/链接失败，不强改旧退出码。
- `--json` 旧 compile.v1 单文档：按 [compile-json.md](compile-json.md) 保留 cxc.compile.v1、ok、exitCode、diagnostics、factsStatus、stdout/stderr + Encoding + Bytes；命名产物仍写原目标路径。无编译输入/driver rejection 返回 compile.v1（exitCode=2），普通 query 错误为 cxc.error.v1。不得把 stderr 合并 stdout、丢无效 UTF-8 或改现有 schema。
- `--help/--version/--print-plan --json` 保留 cxc.driver.v1；新 plan 默认复用该格式，新增 key 必须可选且协商。capabilities 新 schema 设 cxc.capabilities.v1，声明命令/选项与事实格式版本而非泛称“supports everything”。
- interpret JSON 保持现有 format=cxc.interpret.v1，不能偷换 schema/name。REPL --jsonl 保持每事务记录、实际已有格式；解释失败和被解释程序退出状态按现行协议分开；不因记录输出成功而报告解释成功。
- facts 写法遵循已有 [diagnostic-facts](diagnostic-facts.md)、[gpu-lowir-facts](gpu-lowir-facts.md) 等 producer；部分支持/未执行/失败必须可区分；绝不以渲染出的 warning 文本反推 typed facts。stderr 人读、stdout 单文档、JSONL 事件、主产物、sidecar 五类路径明确互斥/分离。
- input/output path 冲突先拒绝；新 sidecar 用独立文件，不能覆盖输入或主产物。进程中断导致无文档/截断是 invocation error，不合成 ok。

## 7. 可执行验收（测试应使用新构建的真实 CXC）
由测试 fixture 创建 tempdir，使用 argv array 而非 shell 拼接；原入口与新入口都使用实际 CXC，读取 schema/实际输出/退出码。下列只列计划，不是已通过证据；每条需功能源码 + 对应测试源码 + 实际通过才勾选。

| 编号 | 真实执行 | 必须观察 |
|---|---|---|
| P0.1 | cxc good.cpp -c -o good.o；cxc good.o -o app；执行 app | 对象/可执行文件实际生成、退出结果正确 |
| P0.2 | cxc -E good.cpp；-S ...；-fsyntax-only ... | 预处理、汇编、只检查有各自真实阶段和结果；无额外 ELF |
| P0.3 | cxc -c good.cpp -o --json | 文件字面 --json，stdout 不出现 compile envelope |
| P0.4 | cxc plan good.o -Xlinker --json -lfoo -lbar -o app --json | plan JSON 中转发值和库顺序保留，不生成 app |
| P0.5 | cxc --help；cxc help emit；cxc emit --help；cxc --version --json | 新旧帮助对应真实能力，version schema 不变，无输出文件 |
| P0.6 | cxc plan --backend=native -c good.cpp -o absent.o --json | requested/resolved backend，正确 argv，无 absent.o |
| P0.7 | cxc --backend=gcc --compile-device=gpu -c good.cpp；cxc --backend=native --runtime=shared good.cpp | 受限组合拒绝，未产文件 |
| P0.8 | cxc --backend=invalid -c good.cpp；cxc -o | 精确缺值/未知 enum 非零 |
| P1.1 | cxc emit ast good.cpp -o ast.new；cxc --emit-ast good.cpp -o ast.old | 实际 AST 含 fixture 声明，等价结构 |
| P1.2 | 用其他四种 KIND 重复 P1.1；含有语义错误的输入 | 每种生产真实对应数据，不误报语义通过 |
| P1.3 | cxc -c good.cpp --compile-facts F -o good.o；旧 emit-compile-facts 调用 | 真实对象和原 facts 数据（按已实现阶段） |
| P1.4 | native ELF link + --link-facts F；-c + --link-facts F | 真实 ELF/link facts / 明确拒绝 |
| P1.5 | interpret fixture.cpp -- --json '' --；旧 argv flags 对等调用 | 被解释 fixture 验证 argc/字面 argv；无 compiler JSON 误触 |
| P1.6 | interpret scalar.cpp --entry f --arg KIND:VALUE；重试加 -- args | 实际函数结果；混用被拒绝 |
| P1.7 | cxc plan --interpret fixture.cpp --json | 只读；无解释执行副作用 |
| P1.8 | cxc --json -c error.cpp；cxc --json -E good.cpp | 一文档、真实错误、Encoding/Bytes、进程与 envelope 状态相符 |
| P1.9 | --strict 与 --safety=strict 正反输入；--verified 与 strict 混用；--portable + legacy | 保留真实严格模式诊断及禁止组合 |
| P1.10 | cxc repl --script session.txt --jsonl | 实际多消息会话状态、合法 JSONL、错误不假装成功 |
| P1.11 | 单文件 -o 与 facts 同路径，source 文件作为输出 | 明确拒绝，fixture source 原内容保留 |
| P2.1 | CMake CMAKE_CXX_COMPILER=cxc 示例、Ninja 与 Make、xmake | 真实各自 configure/build/run、实际 flags 兼容 |
| P2.2 | CX 新/旧 compiler capability 组合；CXLINT/CXLSP 旧 facts 路由与新路由 | 独立发布、真实 facts 消费、CX 自身 CI dogfood |
| P2.3 | 实际支持的 target/runtime/device combinations；实际 GPU 单批测试 | 产物 ABI/运行结果、实际阶段 GPU 同 CPU 语义；不可用标 blocker，不勾选 |

GPU 测试仅当 CPU 源码/编译/普通测试完成，集中一次使用已有 Colab 授权资源；不将软件模拟宣称为 GPU 路径通过。当前 CXC 编译任务未完成时先编写实现和 test source，不启动重复重编。

## 8. 设计参考（官方）
[GCC Overall Options](https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html) — 标准 CLI 阶段与链接输入；[Clang driver](https://clang.llvm.org/docs/CommandGuide/clang.html) — 语言和阶段入口；[rustc CLI](https://doc.rust-lang.org/rustc/command-line-arguments.html) — emit/target/诊断的清晰职责；[Cargo run](https://doc.rust-lang.org/cargo/commands/cargo-run.html) — 程序参数 -- 边界及项目运行；[uv CLI](https://docs.astral.sh/uv/reference/cli/) — 高层任务式命令分组；[Bun runtime](https://bun.com/docs/runtime) — 简洁工具体验与 runtime/包管理边界。
