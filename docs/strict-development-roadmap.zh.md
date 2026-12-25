# CXC Strict：从局部诊断走向可组合、可验证的 ISO C++ 安全子集

调研日期 2026-12-25。关联 CX 06/14/15/18/19/21/33。目标保留 ISO C++ 语法、对象模型、正常工程/ABI 和明确的安全策略，不宣称整个 C++、任意第三方库、所有后端或所有并发程序已获 Rust 级内存安全。Strict 不应仅增加警告，也不强制开发者把现有代码重写为新语言；未来 Verified 应有可组合的更强保证，但名称不等于已经完成端到端证明。

## 1. 当前基础与关键缺口

- manual/safety.mdx 描述 hosted GNU frontend：解析真实授权、基于类型及重载决议，检查危险操作、部分 move/init、borrow last use、optional 状态、容器失效、返回借用、部分异常路径及 task 捕获。sdk/gcc/cxc-safety-{graph,flow,effects,calls,range,ops,visit,...}.inc 是主要实现点。若干标准类型/API 特判不能外推为通用完整效应系统。
- Native LowIR 路径已有 dev/src/gpu_compile/native_strict_{local_policy,lifetime_policy,exception_flow}.cpp 与 strict_facts.cpp 等局部/异常事实及单测。Native 与 hosted 是两个生产实现；不同的接受、拒绝或诊断不能冒充已经统一。
- CX manual/zh/safety.mdx、src/safety.cpp、src/strict.cpp 已有 legacy/strict/verified、native/portable guarantee、编译器 capability gate、分类 unsafe、依赖策略、预算和 JSON 报告。项目编译退出状态、报告完整性及实际覆盖才有权威。
- formal/Strict/ 已有 Core、Validator、Analysis、Boundaries、Numeric、Movement、Protocol、Parallel、Storage 等 Lean 模型。docs/strict-proof.md 记载 Strict.validated 定理：给定完整准确的 typed effects，有限执行路径具有合法运行及 ownership/loan invariant；源 C++ 到 effects 的映射完整性、任意 alias/FFI/并发/ABI/优化/机器码不在该定理保证内。历史 corpus 与 hosted 922 例属于已有记录，不是本次重新执行的证据。
- **首要缺口**是 hosted 与 native 都产生同一语义合同下的有覆盖标记的真实 typed effect/CFG、canonical storage 和可组合调用摘要，并收紧源码到运行检查的可信边界。否则局部规则再多也不能组合成可靠跨模块保证。

## 2. 一手资料：取其方法，不复制不适合 C++ 的语义

| 参考 | 启示及界限 |
| --- | --- |
| [WG21 P1179R1](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1179r1.pdf) | Owner/Pointer points-to、局部 CFG 和失效适合普通 C++ 常见 dangling，不能代替全程序保证。 |
| [WG21 P3081R2](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3081r2.pdf)、[P3589R3](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3589r3.pdf) | profile 附加规则、局部豁免和库接口的保证。它们是提案/框架资料，不宣称每项已成为生效标准；CXC vendor attributes 保持 ISO attribute 语法。 |
| [Safe C++ P3390](https://safecpp.org/P3390R0.html) | 借用活跃区、排他性、初始化、unsafe 边界、safe library 是系统设计；也改变部分类型/ownership 语义，不能直接复制到 ISO C++ 对象模型。 |
| [Rust MIR borrow checker](https://rustc-dev-guide.rust-lang.org/borrow_check.html)、[NLL](https://rustc-dev-guide.rust-lang.org/borrow-check/region-inference.html) | typed CFG 的 liveness/outlives、初始化、移动、借用冲突数据流。借鉴 canonical places/regions 与检查流程，不把合法 C++ reference/move 直接当 Rust。 |
| [Clang Lifetime Safety](https://clang.llvm.org/docs/LifetimeSafety.html)、[attributes](https://clang.llvm.org/docs/AttributeReference.html) | lifetimebound/noescape/capture、owner/view、局部 flow 和可解释因果链；准确跨调用摘要改善判断，警告或启发式不等于健全的拒绝规则。 |
| [Rustonomicon Send/Sync](https://doc.rust-lang.org/nomicon/send-and-sync.html)、[Clang Thread Safety Analysis](https://clang.llvm.org/docs/ThreadSafetyAnalysis.html)、[C++ data races](https://eel.is/c++draft/intro.races) | 区分 transfer/share、内部可变性、锁 capability 与 happens-before。const/shared_ptr 不能推导线程安全；锁注解不证明全部原子/无锁协议。 |
| [C++ object lifetime](https://eel.is/c++draft/basic.life)、[exception destruction](https://eel.is/c++draft/except.ctor) | 对象寿命不等于存储寿命，异常退出须销毁实际完成初始化的子对象。不能只按词法作用域或类型名猜。 |
| [C++ hardened preconditions](https://eel.is/c++draft/structure.specifications)、[libc++ hardening](https://libcxx.llvm.org/Hardening.html)、[UBSan](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html) | 动态前置检查保护适用路径；静态消除必须有依据，释放构建也不默默关闭。ASan/TSan 是测试诊断，不是任意程序的证明。 |
| [Lean kernel](https://lean-lang.org/doc/reference/latest/)、[RustBelt](https://plv.mpi-sws.org/rustbelt/popl18/)、[CompCert](https://compcert.org/man/manual001.html)、[Alive2](https://github.com/AliveToolkit/alive2) | 分离小 checker、可组合安全库义务、语义保持、实际 IR 变换验证。都有各自语言/IR 与假设范围，不能引用它们就证明 CXC；逐层缩小 CXC 自己的 TCB。 |

## 3. 明确策略合同（建议，尚未全部实现）

- legacy：普通 ISO C++ 编译及可选分析；无 Strict 保证。strict：支持的规则默认执行，危险操作需精确分类局部 unsafe 授权，未知按规则保守拒绝或采用已证明适用的运行检查；授权不能使 UB 合法。verified：沿用已有禁止 unsafe 授权与依赖策略，在新增覆盖域中以完整事实和可核查合同为接受条件；缺事实、超预算、不支持的动作不得隐式变成已证明。portable：对依赖特定 native 插桩的行为额外静态限制或要求标准 C++ checked API，明确预处理、外部库及目标语义假设。
- 分别报告静态确定安全（仅针对列明规则）、适用的运行时前置检查、显式授权及未证明义务、拒绝/unknown/不完整。Nonnull 不意味着活动对象；边界检查不能消除 UAF，atomic 不意味着复合操作不竞争。
- 四层证明独立：①真实 CXC 编译及诊断；②运行时前置检查的范围/目标；③依赖/跨语言/动态库合同；④Lean/翻译对应定理范围。通过的测试数量、Lean 单一定理或 sanitizer 无报告不能冒充全程序安全。
- 不悄悄改变 C++ overload resolution、已定义 moved-from 状态、异常或布局；限制原本合法行为时作为额外规则明示。先从可见定义推断信息，并校验真正需要跨边界的合同；陌生类型不因名字与标准库相同被认作 SDK 安全类型。

## 4. 优先级、工作流与实际交付门槛

| 优先级 / 活动 | 具体工作 | 必要验收 |
| --- | --- | --- |
| P0 06A/33A | 统一 typed effect IR 与 coverage：真实解析声明、选中重载/模板、目标布局、source span、normal/exceptional CFG；定义 init/read/write/move/borrow/end/invalidate/escape/check/call/unknown。Hosted 与 LowIR 同语义合同。 | 实际 C++ 实例产生事实，支持、unknown、不支持可辨；源位置可回溯，任何影响安全而遗漏的边不能接受为完整。 |
| P0 06A/33A | canonical place/storage epoch：root 非拼写；字段、数组/切片、subobjects、overlap/union、地址重用和 placement 的生命周期代；may/must alias、部分 init/move、active member。 | 字段独立正例；可能重叠、字段移动后读、旧世代借用、容器扩容/释放、optional/variant 重置负例；合法 moved-from 与额外策略区分。 |
| P0 06A/03B | NLL + 固定点 dataflow：反向 liveness、前向 ownership/loan，join 对 definite facts 取交、可能来源/失效取并，按需保留 guard correlation；循环闭包与预算不足保守拒绝；reborrow、临时值、调用多参数冲突。 | 最后使用后可重用；任一 branch/loop/catch 非法拒绝；数组部分 init、重叠参数、lambda/reference_wrapper/view 嵌套。 |
| P0 06B/03B/07A | 异常/销毁与资源义务：构造中断的已完成子对象逆序清理、临时、移动后的 EH、return 构造/析构、RAII exactly-once；接已有 EH stack epoch/facts。 | 正常、catch、cleanup/resume、早退、throwing destructor 的受支持路径准确；未知析构不提前结束 loan；仅执行安全/受控 trap 样例。 |
| P0 06B/07A/25A | 动态/portable 检查保真：实际整型提升/位宽、算术、除法、shift、下标、空值、对齐、支持的 representation 检查先于 UB 或不可逆操作，优化后仍成立；未知 provenance 不能靠非空替代。 | debug/release 与真实后端；负例只执行合法受控 trap（在非法操作之前），合法运行和 portable checked API。 |
| P1 06A/33A/19A | 函数/模块 effect summary：前置、reads/writes、moves、invalidates、escape/capture destination、return origin、normal/exception effects、task、unsafe categories；基于实际 overload/specialization/receiver；visible body 推断并校验声明，virtual/函数指针保守组合。 | TU/module 调用、lambda/callback/type erasure、递归 SCC、virtual override 合同、opaque call 使相关事实失效；替换实现/配置后摘要和消费者准确失效。 |
| P1 06A/18A/18B/07B | safe SDK contracts：owner/view/borrow、checked arithmetic/result、span/iterator/range、optional/expected/variant、容器和自定义 allocator/deleter；必要 unsafe/FFI 通过有前置/后置义务的封装。 | std 与自有 API 真实 typed fixtures；用户同名类型不误识别；不能把外部库的未证明契约称为 verified。 |
| P1 06B/18B/29A/33A | 资源 typestate：file/socket/handle、locks、task/cancel/join、transaction；move transfer 与 abandon 分开。 | 支持的资源协议不泄漏/不 double close，错误和取消路径；opaque resource 保守，不能宣称无 deadlock 或必然终止。 |
| P1 06B/18B/25A/33A | 并发/内部可变性：owned transfer/share、thread-affine guard、生命周期捕获、共享写需已知互斥/读写 capability 或已建模 atomic 协议；scope/join、coroutine suspend/resume/destroy 分别建模。 | 先受控 task move 和锁保护，拒绝已知无锁竞态、guard 提前析构、dangling callback/suspend loan；不从 const/shared_ptr 推导 race freedom；未知 lock-free/order 保守。 |
| P1 06B/07A/14A | Lean composition：源码 typed CFG 与 effect 对应轨迹，证明 transfer/alias、may/must join、循环闭包、外部 summary 合成、portable/native check 插桩和消除的 refinement；缩小 TCB。 | Lean 真正接受新增定理、说明假设与模型域；实际 CXC typed facts 和适用 fixture 成功，缺事件不能当证书；formal-only/producer/consumer/runtime 证据分开。 |
| P2 14A/14B/03B/07A | 翻译与优化保持：在受支持 LowIR 子集证明 lowering，必要时采用类似 Alive2 的局部变换验证；trap 消除/移动不能引入 UB 或改变可观察副作用。 | 实际 pass 的 soundness/refinement 条件和负例；不以有限验证/核心 theorem 冒充完整机器码证明。 |
| P0 01A/04B/06B/15/19A/21B | CX 策略/诊断：正常 build/run/check/test/CI fail-closed 检查 compiler capability、完整报告、真实依赖 mode 与授权预算；稳定 rule id、origin/invalidation/use、unknown cause、合同来源与修复提示；真实 LSP/Lint 消费。 | 模式正确；依赖/配置/cache 变化不能复用旧政策结果；未启用规则不算验证。遵循现有不交叉审查的开发方式，不新增人工/交叉审查流程。 |
| P1 06A/03A/01A | 检查器成本：typed facts 单次生产、函数 worklist/liveness/bitset、真实摘要安全复用，预算/宽化后显式 unknown；阶段时间接编译速度专项。 | 局部变化只重算相关摘要，不能为了速度绕过检查或放宽规则；只按真实热点优化。 |

## 5. 测试与交付顺序

1. 先恢复/稳定 hosted 与 native Strict 前端及现有 SDK 自用测试；提交 typed effect/coverage 合同、数据结构和测试源码，再按真实依赖编译。当前已恢复 M1 seed，完整新 CX/CXC 尚待联动。
2. P0 先补 place/epoch + NLL/alias + EH/动态检查。正例保护可用性，负例检验已支持错误拒绝，unknown 检查 fail-closed；只执行确定安全或可控 trap 测试。有限测试是回归，不是 soundness 证明。
3. P1 独立编写函数/模块 summary、SDK 类型/资源协议、并发/coroutine 实现和测试；实际 producer/ABI/接口就绪才联合编译。并发先 owned transfer、scope/join 和受控锁能力，不承诺任意并发。
4. Lean 在现有模型下增量扩展 place/epoch、join、异常、summary、transfer/lock；每条定理写清假设、范围和未覆盖。源码 typed effects 对应是前置，不把单独模型 theorem 或 fixture 通过包装成整部 ISO C++ 的安全保证。
5. CX 自身 dogfood 按 Core、FS/Async、IPC、API/resource 等模块采用 strict/verified；依赖 mode 与必要局部 unsafe 明确，不通过隐藏告警或降级来“通过”。实际 CXLINT/CXLSP 消费真实事实。按模块实际测试，不建立无关基线、核验哈希、交叉审查或过早优化。
