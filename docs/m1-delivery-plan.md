# Milestone 0.1.0-m1: CXC delivery and dependency contract

CXC is independently maintained on the milestone branch. CX is the downstream project/package, installer, CI and tool consumer. The shared 64 workstreams are assigned by actual contracts, not 64 simultaneous compiler processes. Independent execution assignments use GPT-6.2 Astra with actual dependency and available execution slots; do not claim all 64 processes are concurrent. Full CX plan resides in its own repository at docs/milestones/m1-delivery-plan.md.

## Completion gate

Write the implementation and positive/negative/regression tests while unrelated prerequisites are pending. Compile and run when actual dependencies are ready. Check a functional item only after implementation, corresponding test source and actual passing execution; compile-only and source-ready remain open. Require actual integration and platform tests to close their parent. Historical evidence does not become new recovery-run evidence. Use CX dogfooding, ast-grep, Ponytail, RTK, omp-lsp-codex and omp-dap-codex when needed. No unrelated baseline, hash verification, cross-review or premature optimization. Only use existing authorized GPU runtime after the device test batch is ready; release it promptly.

Compiler throughput: [PA36 C++ user projects](performance/user-project-compilation-roadmap.md). Strict: [compositional contracts](strict-development-roadmap.zh.md).

## Cross-repository lanes with CXC implementation or product contracts

| Lane | Function | Dependency and deliverable |
|---|---|---|
| 03A | CXC 词法、语法、类型与模板 | CXC 语言前端实际语义→03B/06A/12A/33A；词法独立。 |
| 03B | CXC typed AST、Lowering 与语言库 | CXC typed IR/标准语义→07A/25A/27A；接受语法不等于正确 lowering。 |
| 04A | CX/CXC 新工具链自举与 dogfood | 03B/07A/01A/28A→新 CX，旧种子只作桥接；两仓独立提交。 |
| 04B | CI、组件装配与发行候选 | 04A 新工具、31A/31B 测试、28B 包安装→真实 CI、装配/升级；不提前发布。 |
| 06A | CXC Strict 规则、资源和生命周期 | 03A/B typed AST/CFG，规则和正反例；向 33A/25B。 |
| 06B | CXC Lean 语义模型与 Strict 证据 | 06A 已稳定的规则证明及边界证据；先功能，不提前基线。 |
| 07A | 原生 LowIR ABI、运行时与链接 | CXC 03B IR→实际 ABI/链接/运行，给 07B/10A/20A/22A；CX named native link graph。 |
| 07B | CX 自包含 SDK、目标工具链与用户消费 | CX SDK 打包和项目目标解析使用 07A 真实产物，联合 28B/04A。 |
| 08A | CUDA/cuDNN 用户工具链集成 | 07B SDK/25B 设备接口，CUDA 编译运行调用源码与测试。 |
| 08B | LFM2.5-350M DAPO 运行（用户已豁免，不执行） | 其余 26B 张量模型与 08A 真实设备路径、训练功能和测试仍独立；GPU 节约使用。 |
| 10A | CXC Wasm/WASI Lowering 与 ABI | 03B/07A IR、ABI、WASI runtime 与 linker 源码。 |
| 10B | CX Wasm 目标、SDK、运行与测试 | 10A 真实产物→07B 和 CX 项目 target/link/run/test。 |
| 12A | CXC Cpp2 前端、类型及约束 | 03A 语义、06A Strict；Cpp2 parser、类型、语法正反例。 |
| 12B | Cpp2 lowering、互操作、源映射 | 12A+03B/07A→Lowering、原生 ABI、精确源映射→13A/15A/19A。 |
| 14A | CXC IR/规则的 Lean 形式模型 | 03B/06B/07A 稳定 IR 语义后证明，不提前做基线。 |
| 14B | 优化变换证明及后端验证 | 14A 形式模型、25B transform→可验证等价性，功能后阶段。 |
| 15A | CX 诊断事实模型和结构化报告 | 03A/06A/12B 真实报告，18A Error；提供稳定 schema。 |
| 15B | 诊断建议、源映射及编辑器消费 | 15A + 13A 源定位→19A/21B/33B 消费；unknown 保留。 |
| 20A | MSVC 工具、CXC ABI 与依赖发现 | 03B/07A/02A，MSVC 工具链发现、编译/链接 target。 |
| 20B | CX MSVC 构建、诊断与 Windows 联合 | 20A+02B/15A 真实诊断、模块、PDB、安装与 Windows 验收。 |
| 25A | CXC CPU/GPU 词法、语义与共享 IR | 03A/B/06A/07A 真实共享阶段，CPU 测试先行，设备接口源。 |
| 25B | CXC CUDA 设备调度、分析、机器码与链接 | 25A 共享 typed IR+07A ABI→nvcc、真实 GPU 调度/机器码/链接；小批测试。 |
| 26A | CX Tensor CPU、dtype、算子与图 | 18A/16A 内存模型，CPU 算子、图、梯度、独立 native 单测。 |
| 26B | CX Tensor 模型、训练及 CUDA 后端 | 26A+25B/08A，GPU 算子/模型/训练消费；08B DAPO 已获用户豁免。 |
| 27A | CXC LowIR 解释器与标准库调用 | 03B/07A typed IR、有界 Memory、真实标准调用；独立定向测试。 |
| 27B | CXC REPL、脚本、CX CLI 和 SDK 集成 | 27A/07B/18B，REPL 独立、脚本与正常 CX CLI/SDK 消费。 |
| 33A | CXC 真实 typed facts/CFG 生产端 | 03A/B/06A/12B 真实类型、CFG、调用、源映射；不生成未知结论。 |
| 33B | CX CxAanalyzer 语义消费、查询与集成 | 33A+01A/13A/15A 引擎消费→21B/19A/04B 实际联合。 |

03A → 03B → 07A → 07B → CX package/host build; 03A/B → 33A → CX 33B/21B/19A. 06A → 06B → 14A/B real proofs and supported model boundaries. 25A → 25B → 26B/08A → 08B. 03B/07A → 27A → 27B. Do not claim complete language safety or compiler acceptance from isolated tests.


## 03:55 四项门槛 / Four-part gate

Each independent activity owns its module documentation draft as assigned in [draft ownership](drafts/README.md). Prepare implementation, corresponding tests and documented draft before compilation; unresolved prerequisite means write all three first, compile and test once prerequisites are real. Check only after actual implementation, corresponding test source, actual passing execution and draft completion. Mark unverified scope explicitly. 05A/05B organize and integrate without replacing the module owner. No publication or deployment.

### 12:39 SGT delivery gate: unit and instrumentation tests

All 64 A/B work streams must prepare implementation, unit-test source, applicable instrumentation-test source, and their own draft before compiling/running that scope. Instrumentation is focused on real execution: instrument an actual operation boundary with a test-local probe, counter, trace/event sink, callback, timing/coverage hook, controlled fault-injection seam, or use an existing production instrumentation interface. Assert observed behavior against the expected contract (for example compile/link action count and dependency invalidation, diagnostic disposition, allocation/ownership lifecycle, callback ordering, wire/IPC frames, optimizer update/rollback and device launch/synchronization). A passing output-only unit test is not automatically an instrumentation pass. Where a separate probe is inapplicable, record why and what real runtime observation establishes the relevant contract; do not fabricate a signal or build an unrelated baseline.

Record unit and instrumentation test sources, the actual commands and results separately, and update the module draft with the verified scope. Source-ready, compile-only, skipped, unavailable-platform and failed results remain pending; a previous unit-pass row is evidence only for its tested scope, not implicit coverage of newly required instrumentation. Prioritize missing applicable instrumentation for previously accepted scopes without losing their historical test evidence. Parent closure requires the actual dependent and integrated tests. Do not weaken Strict, introduce hash verification, perform cross-review, create unrelated baselines, or prematurely optimize. Use real CX self-dogfooding/CI and only necessary authorized Colab GPU runs; direct DAPO waiver remains confined to DAPO.

### 12:50 SGT primary-source research
Each compiler/SDK and cross-project activity actively consults the relevant public language standard draft, WG21 papers, official implementation documentation and upstream source/tests as appropriate. Record specific contract, URL, version/edition and how it changes the real implementation/test/draft. Research never substitutes for actual compiler/SDK execution or instrumentation.
