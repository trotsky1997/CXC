# CXC CLI 重新设计：稳定编译器驱动与显式编译器工具

2026-12-25，milestone/0.1.0-m1。**设计合同，不是已交付命令清单。** CX 负责项目/包/工作区编排；CXC 是可独立运行、可被 CMake/Ninja/xmake 或其他构建系统当作 CC/CXX 使用的编译器驱动，两仓独立交付。

## 一手资料与边界

- [GCC Overall Options](https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html)、[Clang driver guide](https://clang.llvm.org/docs/CommandGuide/clang.html)：默认 compile+link，`-E/-S/-c/-fsyntax-only/-o` 保持熟悉语义，输入和 linker 参数的顺序有意义。CXC 不能因采用现代 CLI 而打破已有构建系统调用约定。
- [rustc CLI](https://doc.rust-lang.org/rustc/command-line-arguments.html)、[rustc print options](https://doc.rust-lang.org/stable/rustc/command-line-arguments/print-options.html)：清晰区分生成产物、目标与代码生成设置、诊断格式、只读能力查询。高级报告可以是机器输出，不必让终端默认输出全部编译内部细节。
- [Cargo run](https://doc.rust-lang.org/cargo/commands/cargo-run.html)、[Cargo 外部工具](https://doc.rust-lang.org/cargo/reference/external-tools.html)、[uv CLI](https://docs.astral.sh/uv/reference/cli/)、[Bun runtime](https://bun.sh/docs/runtime)：高层项目任务简洁，程序参数明确 `--` 边界，项目结果与构建事件流区分；但 CXC 不承接包管理、工作区解析、registry、cache 协议、项目运行或自动工具下载。

实读 native driver help：CXC 默认自由编译 flags，repl 为独立入口；`--print-plan/--print-config/--plan` 同义，`--emit-ast/types/semantics/editor-facts/lowir` 与 `--emit-compile-facts=FILE/--emit-link-facts=FILE` 名称相似但前者是主输出、后者是 sidecar；解释主程序 argc/argv 需要 --interpret-argv 加多次参数。现有 `--json` 随动作输出 compile.v1、plan 或 version；不能换 schema 后让旧 CX 突然拒绝。当前实际默认 hosted 有条件选 GCC、某些 emit/解释路径选 native，GPU 明选 hosted 等不支持组合必须真实拒绝，不能宣称所有模式都等价。

## 公开界面

### 1. 驱动入口（稳定兼容）

```bash
cxc main.cpp -o app
cxc -std=c++23 -O2 -c src/main.cpp -o main.o
cxc main.o library.a -lm -o app
cxc -E source.cpp
cxc -S source.cpp -o source.s
cxc -fsyntax-only source.cpp
cxc --target <triple> -c source.cpp -o source.o
```

语义保留熟悉的 C/C++ driver，接受当前实际受支持的 C/Cpp2/C++ 输入与 flag。默认不改输入顺序、链接顺序、输出名或目标; `-l/-L/-I/-D/-Xlinker/-Wl,` 对应适用后端，不把 CXC 参数解释为 CX 项目选项。原 `--version [--json]` 仍可用。参数类型由驱动自己的描述表解释，`-o --json`、`-Xlinker --json` 的值绝不被当成新的全局 flag。没有命令模式时仍 driver；明确路径（`./repl`）保留为输入，不与新关键字碰撞。未知选项必须精确报错；不猜成 shell 命令。

### 2. 显式低层工具（canonical，新入口逐项迁移）

```text
cxc help [compile|emit|interpret|plan|diagnostics|safety|target]
cxc emit <ast|types|semantics|editor-facts|lowir> <input> [-o FILE]
cxc interpret <input> [--entry NAME] [--arg KIND:VALUE] [--max-steps N] -- <program args>
cxc repl [--script FILE] [--jsonl]
cxc plan [driver arguments...] [--json]
cxc capabilities [--backend ...] [--target ...] [--json]
```

- `emit` 选择**一个主产物**（stdout 或明确 -o），不是正常 compile 的隐式附加报告。兼容旧 --emit-ast/--emit-types/--emit-semantics/--emit-editor-facts/--emit-lowir，不依赖 CX 项目。
- 编译/链接事实侧报告使用精确 `--compile-facts FILE` / `--link-facts FILE` 作为 canonical 表达（旧 --emit-compile-facts=FILE/--emit-link-facts=FILE 保留）；报告实际来自对应阶段，未完成/不支持明确状态，不能当成语言通过或完整安全证明。safety-report 独立路径，保持旧格式。
- `interpret` 明确 bounded LowIR 解释执行，不冒充 machine-code run。现有 --interpret、--mode=interpret、--interpret-entry/arg/argv/program-arg/max-steps 等兼容映射；`--` 后原样 program argv，显式 typed scalar 入口和 main argv 入口冲突时拒绝，不猜测类型。CX 用户执行本地可执行产物仍用 `cx run`。
- `repl` 保持现有会话、script、JSONL，明确有界支持范围，不暗示完整 C++/GPU 解释。发布/宿主需实际配套 cxc-repl/cxc-interpreter 产物验证。
- `plan` 只读解释请求如何成为实际 driver argv、目标、编译后端、运行库、执行设备和输出，保留旧 --print-plan、--print-config、--plan 形态。plan 并不编译，不得声称实际支持或运行过。
- `capabilities` 返回版本化 machine capabilities 及实际可选择后端、目标/ABI、hosted/native、facts/interpret 支持边界；编译器不存在或不支持就明确失败。不把硬编码列表当实际安装数据。

## 3. 选项轴必须正交

| 轴 | Canonical 含义 | 行为约束 |
|---|---|---|
| Language | `-std=c++23|c++26|c++29`、实际 C dialect | C++29 仍 working draft；实验语法需要显式 features 和真实支持，不能由提高 std 默认为所有能力 |
| Backend | `--backend=auto|native|gcc` | auto 可选择可用实现并在 plan 解释原因；明选不支持组合报错，不悄悄换引擎 |
| Target | `--target=<triple>` / ABI | 目标文件 ISA/ABI/OS，与当前机器和 compiler device 区分，不等于 GPU |
| Compile device | `--compile-device=auto|cpu|gpu` | 编译某阶段的执行资源；GPU 仅实际可用支持阶段 opt-in，不能改变目标 ISA 或默认算法语义；unsupported/unknown 显式 |
| Runtime/ABI | 保留目前 --runtime=auto/static/shared/freestanding | 为后续拆分设计：hosted/freestanding profile 与 runtime 链接方式 auto/static/shared 是不同字段。先保持原 flags，等明确冲突合同与测试再开放精确新选项，不能枚举新 flag 即宣称兼容 |
| Safety | legacy/strict/verified；portable 正交 | 现有 --strict/--verified/--portable 与报告保留语义和冲突限制。后续 canonical --safety=<mode> alias 仅在真实可表达当前政策时使用，不能降低检查、把未分析当通过；Strict 不是锁或网络开关 |
| Link | 常规 -l/-L/-Wl/-Xlinker 及当前 --linker=cxclinker | 明确链路实际支持；静态 archive 顺序、ABI、系统 runtime 兼容和诊断不重排 |

例如 `cxc --target=x86_64-linux-gnu --backend=native --compile-device=gpu -c main.cpp` 指请求 GPU 参与某个编译阶段，产物仍为目标 x86-64。明选无法支持就报告，不伪装为 CPU GPU 结果；device=auto 可以选择支持路径但 report 必须真实。

## 4. Diagnostics 与机器接口

三类输出不混用：

1. 用户终端诊断（stderr；源位置、诊断编号、建议、退出码）。
2. 单动作机器结果（stdout 一个明确 schema，旧 --json compile.v1/plan/version 保持可兼容，新增形式版本化或精确协商，不覆盖旧字段契约）。
3. 持续事件/解释会话 JSONL（只有显式需要），sidecar facts 写用户指定文件、保护普通编译主输出；如果 -o 与 sidecar 指向同一路径等冲突必须拒绝。诊断的 unknown/unsupported/to-be-checked 与成功分别报告，no source rewrite unless explicit.

CX 与 CXC 使用 capability/协议版本协商。新 CX 先询问 actual compiler capability 再选 canonical/legacy argv；旧 CXC 没有新模式时继续可用旧行为或报精确缺支持，不能要求两仓必须同一提交/同日发布。旧 --json、--backend、--compile-device、--runtime、--strict、--interpret、--emit-* 使用历史结果接口与退出码。

## 5. 分期落地与实际测试

P0：现有 driver 参数模型归一化 Request/Action，单一参数描述/消费，明确值归属和 -- 程序参数边界；通过实际旧 GCC/CMake/Ninja 风格命令和当前 CXC 完整 argv 测试，保持链接顺序、编译/链接/只检查/预处理。兼容测试不是无关性能 baseline。
P0：短 help/分组 help/plan/capabilities 和 JSON 选择，测试空输入、未知/冲突、实际 backend/device/target/profile 支持拒绝；兼顾 CXC/native/hosted 与 CX 消费。
P1：emit canonical action、编译事实 sidecar、interpret/repl typed arguments。新旧实际文件、AST/LowIR、实际物理 source range/CXLINT 语义、正确输出、真实 native object/host link/run、正反例编译行为。
P1：明确诊断/事件/exit schema 与 CX 集成协商，CI 执行新入口和兼容入口；旧脚本持续工作。
P2：实际跨工具 CMAKE_CXX_COMPILER/xmake/Ninja/Make 及平台接口、真实目标产物运行；按各语言、ABI、设备、Strict、解释器范围独立验收，未支持平台/功能不勾选。

每项先实现并写真实正反回归测试，依赖实际就绪才编译跑测；只有功能、对应测试源码、实际通过同时具备才完成。CLI 设计不应干扰进行中的 CXC/CX 自举，不引入无关优化、交叉审查、手动 hash 核验或基线。


## Approved detailed implementation contract

[CLI driver contract](cli-driver-contract.zh.md) is the normative command/argument, compatibility, diagnostic and executable acceptance specification. Roadmap implementation remains unchecked until functional source, corresponding tests and actual test execution pass.
