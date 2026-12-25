# CPPGM Assignment Roadmap

This is the canonical assignment order for the active assignment buildout.
Detailed contracts live in each `paN/README.md`; implementation is cumulative
under `dev/` and `dev/src/`.

## Milestone dependency stages (48 sequential, non-overlapping scopes)

Stage 01 is retained; the published stage 02 ordinary acceptance is historical. Stage S02-r2 is active and reopens the exact S02 contract under the safety, bounded-resource and actual Strict requirements. CXCfronted is CXC’s self-developed Native C++ frontend. Native is the primary acceptance backend: source-built CXC with CXCfronted performs real preprocessing, typed analysis, safety diagnostics, LowIR and object generation without a hosted C++ frontend; compatible pure CX/CXC links and runs the output. A Hosted comparator may document separate findings but cannot substitute for actual Native execution or current Native Strict proof. Lowering/standard-library prerequisites required for a current stage are explicit, uniquely assigned narrow dependencies; unproved or unsupported features stay open. Each listed scope belongs to exactly one approximately sized stage. For 03A and 18A, only the named subdomains belong to a stage. Open a stage only after its predecessor passes all original requirements in scope: implementation, test source (unit and appropriate instrumentation), documentation draft, and actual passing execution. Prerequisite tools and later evidence are not promoted to completion. Track changes through PRs. A stage-scoped release and milestone may be published only after that entire stage passes; no GitHub workflows or automatic deployment.

- [x] **S01.** 03A PA1–4: preprocessing tokens, literals, conditional expressions, preprocessing and source dependency scanning; 18A Error/Result, shared ownership, allocator, and numeric policies.
  - [x] Source-built pptoken, posttoken, ppexpr and preproc: all original tests pass without editing their inputs/references (67/67, 42/42, 21/21 and 125/125). Source-built CXC native also passes original lexer/driver positive and negative controls.
  - [x] UTF-prefixed C++23 numeric character escapes use the representable code-unit range rather than Unicode scalar validity: actual preprocessing, native ELF/linked execution and five independent negative no-output cases passed; see [03A draft](docs/drafts/03A.md) and `native_numeric_utf_code_units_cli.py`.
  - [x] PA3 phase-four signed/unsigned integer representation, signed wide numeric units, UTF code-unit types, ternary type and short-circuit arithmetic. Actual native preprocessing, compiled/linked program=42, and 6 diagnosed invalid expressions; 03A draft.
  - [x] 03A stage-01 compiler half: separate original milestone tree with only stage-scoped changes, 255/255 original PA1–4 cases, six direct units and eleven actual user-entry fixtures pass (including source dependency scans). Earlier CRLF default regression corrected without changing original references. [Scope and evidence](docs/milestones/stage-01-compiler.md). The joint stage remains separate from this compiler result.
- [ ] **S02.** 03A structural grammar and AST; 18A concrete containers, matrices, ranges; S02-r2 concrete safety, resource and Strict acceptance (including narrow PMR allocator resource provenance).
  - [x] CXC compiler structural PA5 contract: separate released S01 source plus stage-only AST patch, 341/341 original cases, four production units, four actual AST CLI groups including failed-output preservation and actual S01 P1689 regression. [Scope and evidence](docs/milestones/stage-02-compiler.md).
  - [x] S02-r2 public AST transaction: source/selected header identity collision and invalid output target rejected, failed late parse and 4 KiB OS write failure preserve old file and leave no staged artifact. Actual 48-TU/96,000-class/39,597,804-byte output in a 256 MiB address-space budget; direct transaction unit and official PA5 341/341 pass. [Scope and evidence](docs/milestones/stage-02-r2-ast-publication.md).
  - [x] S02-r2 Native Strict bounded scalar scope: closed typed admission, actual CFG initialization diagnostics, scoped reports, genuine Native ELF and executed native-linked program; all unsupported paths reject before publishing an object. Actual independent Native ELF + CXC built-in linker/run42, CFG branch CXN1003, collision/unsupported modes and CXCfronted metadata; readonly alias LowerIR and public Core remain open. No complete Strict or public Core claim. [Draft](docs/milestones/stage-02-r2-native-strict.md).
  - [ ] S02-r2 Native public Core container/standard-library dependency: real consumer source must compile, link, run and meet the applicable safety contracts; ordinary Native direct public StaticVec/Ring/MatrixView and owned Result work with the real CX Result replacement; complete Native Strict aggregate/active alternative, public Core cross-TU/native linker and umbrella blocker remain open. No spoofed macros, fallback or fake SDK.
  - [ ] S02-r2 exact Strict PMR resource-provenance contract: actual new matching frontend rule and product positives plus real local resource/element lifetime negatives; [draft](docs/milestones/stage-02-r2-pmr-lifetime.md).
    - [x] Actual PMR checker on genuine matching-source incremental GNU frontend: all 9 independent strict report checks passed; actual unsafe local resource and element escape both rejected; ordinary raw pointer rule retained. Joint product checks remain pending.
- [ ] **S03.** 18A pure bytes/text/UTF-8/CSV records, excluding filesystem.
- [ ] **S04.** 18A Regex 18.10/18.11 and complete public Core headers/module, excluding CPS.
- [ ] **S05.** 03A name/type lookup, conversions, overload resolution and calls.
- [ ] **S06.** 03A templates, substitution, constraints and specialization.
- [ ] **S07.** 03A constexpr and remaining C++23/26/29 frontend semantics.
- [ ] **S08.** 03B Typed AST and LowIR.
- [ ] **S09.** 18B filesystem, process environment and file transactions.
- [ ] **S10.** 18B async, network and HTTP resources.
- [ ] **S11.** 16A.
- [ ] **S12.** 30A, 31A.
- [ ] **S13.** 07A.
- [ ] **S14.** 06A remaining Strict contracts, excluding the S02-r2 allocator/resource provenance and bounded native-scalar admission/initialization contract.
- [ ] **S15.** 12A.
- [ ] **S16.** 12B.
- [ ] **S17.** 33A, 15A.
- [ ] **S18.** 01A canonical CLI, manifest and workspace; 18.12/18.13 CLI/config consumption.
- [ ] **S19.** 01A package resolution, action graph, compile/link scheduling.
- [ ] **S20.** 01A module batch compilation, BMI, per-TU incremental cache.
- [ ] **S21.** 28A.
- [ ] **S22.** 07B.
- [ ] **S23.** 28B and Regex CPS.
- [ ] **S24.** 16B.
- [ ] **S25.** 29A.
- [ ] **S26.** 29B.
- [ ] **S27.** 30B, 31B.
- [ ] **S28.** 32A.
- [ ] **S29.** 04A.
- [ ] **S30.** 01B.
- [ ] **S31.** 32B.
- [ ] **S32.** 09A, 09B.
- [ ] **S33.** 13A, 13B.
- [ ] **S34.** 15B, 33B.
- [ ] **S35.** 21A, 21B.
- [ ] **S36.** 24A, 24B.
- [ ] **S37.** 19A.
- [ ] **S38.** 22A, 22B, 19B.
- [ ] **S39.** 27A, 27B.
- [ ] **S40.** 02A, 20A.
- [ ] **S41.** 02B, 20B.
- [ ] **S42.** 10A, 10B.
- [ ] **S43.** 23A, 23B.
- [ ] **S44.** 25A, 26A.
- [ ] **S45.** 25B, 08A.
- [ ] **S46.** 26B, 08B.
- [ ] **S47.** 06B, 14A, 14B, 11A, and 18A Lean/Strict joint proof.
- [ ] **S48.** 11B, 04B, 05A, 05B.

**Four-part completion gate (2026-12-25, 03:55 SGT).** A functional checkbox requires implementation, corresponding positive/negative or regression test source, actual successful Native/pure CX/CXC compilation, linking and execution plus applicable safety, performance/resource and Strict acceptance, and the corresponding documentation draft. Prepare implementation, test source and draft before compiling or running tests; if prerequisites are not ready, write all three first, then compile and test after real dependencies are available. Source-ready, test-source-ready, draft-only, compile-only or untested platforms remain open. Record the test entry point, observed result, exact supported scope and draft path. Unverified examples and behavior must be explicitly pending. Preserve historical evidence only for its actual scope; do not count it as a new four-part acceptance without the draft, and fill missing documentation as work proceeds. A parent closes only after its required children and integration tests pass. Each of the 64 workstreams owns its [module documentation draft](docs/drafts/README.md), with 05A coordinating bilingual manuals/reference and 05B local site and docs CI integration. Use a PR to track work; only publish a stage-scoped release and milestone after that full stage's gates pass. No GitHub workflows or automatic deployment. No unrelated baselines, hash checks, cross-review or premature optimization. Use CX dogfooding when available.

| Range | Milestones |
| --- | --- |
| PA1-PA4 | tokens, literals, preprocessing expressions, and full preprocessing |
| PA5-PA7 | AST, types/lookup, conversions, calls, and overload resolution |
| PA8 | LowIR model, reader/writer, and required construction exercises (`lowir`) |
| PA9 | typed Itanium ABI name construction (`abimangle`) |
| PA10-PA13 | procedural LowIR lowering, classes, value semantics, and virtual dispatch |
| PA14-PA19 | templates, metaprogramming, constant evaluation, completion, and integration |
| PA20-PA23 | language and object-model closure through virtual inheritance and RTTI |
| PA24 | LowIR-to-native backend (`lowir2native`) |
| PA25 | separate compilation and the `cppgm` compile/link driver |
| PA26 | host exception metadata and runtime-helper facts |
| PA27-PA28 | host-linkable objects and host C++ ABI/runtime interoperation |
| PA29 | shared assembly constraints, integrated encoding and object behavior |
| PA30-PA32 | hosted source/header compatibility and hosted link/runtime behavior |
| PA33-PA34 | LowIR and machine/backend optimization |
| PA35 | staged self-host ladder and inception |
| PA36 | optimizing the compiler: generated code against its own host-built seed and GCC, compile speed against the host |
| PA37 | wasm32 backend, reusable machine representations, target layout, ABI and module interoperability |
| PA38 (optional) | C frontend using the existing typed LowIR boundary |
| PA39 (optional) | Optimized AArch64 backends and multi-object linking for Linux ELF and Apple Silicon Mach-O |
| PA40 (optional) | Experimental i386 backend and x86 real-mode objects for Linux |

## C++ user-project compilation throughput (PA36, CX roadmap 01.24 / 03.5)

Compile speed is a product goal for ordinary C++ programs; CX itself is one dogfooding workload. See [research, priorities, ownership and acceptance](docs/performance/user-project-compilation-roadmap.md).

- [ ] P0 03A/01A: actual dependency scanner and header/module facts, P1689 interoperability, correct conditional/import/generated/search changes.
  - [x] Native multi-target depfile scoped: actual current CXC -M/-MF/-MP repeated and compound -MT, -MQ for spaces/#/$, actual GNU Make 12 independent fresh/unrelated/newer-or-deleted-header queries across three targets; two empty target rejections without output. Test source and 03A draft complete. P1689/modules/hosted remain open.
  - [x] Native forced-includes dependency scoped: actual ordered -D/-U and -include, cwd vs source decoys, nested selected leaf, actual -M/-MF and -MMD ELF/object+exact dependency paths, positive static_assert18/22, reverse/missing-header/missing-value rejection without usable output. Test source and 03A draft complete; P1689/modules/hosted remain open.
- [ ] P0 03A/03B/07A: optional structured stage time and memory usable by CX build trace; separate preprocess, parsing, lookup/templates, LowIR, optimizer, codegen/link.
  - [x] P0 scoped existing native emitter telemetry: actual stable native two-TU AST/preprocessor, types/semantics instantiation/resolution and LowIR work counters, finite phase/memory fields, positive real branch work; actual test pass after correcting fixture to include real conditional block, both logs preserved and 03A draft. Not structured CX build trace, optimizer/codegen/link telemetry, or performance baseline.
- [ ] P1 03A: reduce repeated lex/parse/lookups/template/constraint/constexpr work without changing language semantics, contexts or diagnostics.
- [ ] P1 03A/03B: compatible PCH/module material, lazy AST, BMI and object separation; non-cascading private edits only when supported; public semantic changes invalidate.
- [ ] P1 03B/07A: optimize measured typed AST/LowIR, pass, allocation, object emission and backend hotspots without reducing optimization/ABI/code quality; expose compatible fast link options.
- [ ] P2 03A/03B: optional isolated persistent compiler worker with bounded memory, correct invalidation and nonresident fallback.
- [ ] P2 07A: compatible incremental link and parallel LTO backend caching; P3 25A/25B: optional GPU work only for real suitable stages with CPU fallback and measured end-to-end result.
- [ ] Joint 01A/04A/04B: run real multi-TU, header, template, generated, module and package workloads; cold, hot, single-TU, shared header, private/public module changes, config/undo; actual correct outputs, work counts, phase time and memory; no unrelated baseline, hash verification or premature optimization.

## ISO C++ Strict and compositional guarantees (CX 06 / 14 / 33)

See [strict research and roadmap](docs/strict-development-roadmap.zh.md). Existing hosted/native facts and Lean conditional proof are foundations, not complete program safety.

- [x] 06B native local stack lifetime policy recognizes producer's real empty/no-work outcome, rejects contradictory coverage and computed-but-not-attempted stage, and cannot assert complete aggregate facts when an owning function stage is unsupported. Direct actual C++23 policy unit passed; actual full native driver compile-facts regression now also passes 2 tests: empty/no-work, computed unsupported provenance and invalid output path. No complete-program proof.
- [ ] P0 06A/33A: unified typed effects/CFG/coverage, canonical places and storage epochs, may/must alias, partial init/move, NLL, joins, loop closure, real exception/destructor edges; actual supported positive/negative/unknown fixtures.
- [ ] P0 06B/07A: native and portable checked operations, trap before UB in debug and optimized targets; do not replace unknown object provenance with a null check.
- [ ] P1 06A/33A: typed normal/exceptional cross-TU/module function summaries with read/write/move/invalidate/capture/return origins, checked contracts, unknown effects and precise invalidation.
  - [x] Bounded native interproceduralEffects producer scoped: actual CXC compile-only no-param literal chain closes exact3 SymbolIds and no nonlocal effects; global wrapper propagates reads/writes, recursion reachable, external noexcept and indirect remain explicit body gaps, exact source locations. Parameterized chain conservatively unknownReads/unknownWrites and both may flags, precision remains pending; preserved initial failed purity control, no executed UB or whole Strict/hosted/cross-TU claim.
- [ ] P1 06A/07B/18A: actual SDK owner/view/range/optional/variant/container and custom-type contracts, checked APIs, explicit FFI obligations.
- [ ] P1 06B/18B/29A: resource typestate, owned task transfer/share and lock capability, exceptional cleanup, cancellation/join/coroutine frame; prove bounded supported domain, not arbitrary atomics or race freedom.
- [ ] P1/P2 06B/14A/14B/03B/07A: Lean effect checker and transfer/join/closure/summary theorems; establish typed frontend/effect correspondence and supported LowIR/runtime-check preservation. Describe trusted boundaries and prove small claims, not whole-language safety.
- [ ] P0/P1 06/04B/15/19A/21B/33B: actual compiler/CX consumer reports, complete/unknown statuses and explainable locations; policy/target/dependency invalidates old results; per-function summaries and conservative bounded analysis. Strict dogfood in actual CX components; reject unsafe negative fixtures without executing UB.

## CX 33A native typed optional observations

- [x] Restore direct selected-function and standard optional specialization identity, distinguishing a default/nullopt prvalue from unknown receiver state and non-standard same-name entities. Actual focused C++23 semantic unit passed; real editor_facts_dump.cpp host object compiled.
- [x] Actual native driver editor-facts CLI and actual CXLINT consumer joint declaration-only fixture passed; exact two default/nullopt temporary member byte ranges and no proven engaged/foreign receiver. No invalid access executed.
- [x] Native preprocessor registers __has_builtin with the proven native __builtin_is_constant_evaluated; unknown false and existing hosted behavior preserved. Real native driver focused positive/negative fixture passes.
- [ ] Real SDK standard-header and flow-sensitive optional integration. Latest actually verified packaged SDK optional fixture remains failed at target bits/gthr-default.h:815:21 (pthread_mutex_timedlock declaration not exposed by current native feature profile). Explicit diagnostic probe with -D_POSIX_C_SOURCE=200809L exposes the genuine pthread header declaration and advances to ext/numeric_traits.h:157:41; compiler default POSIX profile decision remains open. Declaration-only fixture is not whole-function Strict proof; multi-index bracket semantics and general deduced-object support remain open.

## CX 25B CUDA device-unit integration

- [x] The native device-unit target links its actual LowIR model objects; CPU-side Make recipe regression passes.
- [x] Actual Tesla T4 sm_75 CUDA device unit compile, link, execute succeeded after the flow-contract correction. CPU fixed-point test also actually passed: synchronous sweeps include final unchanged sweep (diamond exact 4), empty graph zero rounds succeeds and nonempty zero budget rejects. Actual first T4 failure retained in test history; isolated same recovery snapshot + exact flow patch rerun output PASS: CXC CUDA device unit. Exact tested patch applied to this source; GPU immediately disconnected/deleted. Other GPU acceptance remains open.

## PA9 ABI Boundary

PA9 owns the typed ABI model and Itanium encoder before the compiler first
emits symbols in PA10. The standalone `abimangle` tool adapts normalized fact
files into that model. Compiler stages construct typed targets and call the
same encoder directly; the fact text format is not an internal compiler
transport.

## Required language and assembly profile

The [required language profile](LANGUAGE_PROFILE.md) places the supported
C++14/17 forms and the selected C++20 features in their core lessons. The shared LowIR assembly transport is
introduced in PA8; integrated assembly follows PA28 host ABI work and precedes
hosted compatibility. Normal reports include these required checks.

## Native driver link sources

- [x] CPU native source set lists lexical/analysis overlap helpers exactly once while retaining them in the CUDA replacement set; actual GNU Make source-list regression passed.
- [x] Actual full native CXC driver linked after removing duplicate CPU objects, real editor-facts CLI and CXLINT joint integration passed. This verifies native driver linkage and the bounded observed contract, not full native/hosted conformance.

## Native C++23 consteval statements

- [x] S02 06A/03A native-scalar-scope-v1 narrowly admitted typed native scope, physical compiler-owned builtin provenance (actual #line spoof rejected), same-TU resolved symbol call and scalar control/initialization proof. Actual direct parser/semantic 13 source inputs pass; real Native Strict ELF object + internal native linker/run0, 2 functions/2 initialization partitions/0 errors/unsafe; four exact CX2004 and actual LowIR CXN1003 negatives, remaining unsupported fail closed. Ordinary readonly alias ELF runs but Strict still rejects unproved LowerIR alias coverage. [03A draft](docs/drafts/03A-s02-native-strict-scalar-scopes.md); non-full/Native aggregate pending.

- [x] S02-r2 03A statement/expression resource + Strict scope: right-recursive assignment/co_yield entry uses existing stack guard; direct unit 64-node per chain source coordinates, actual native four ASTs 256 nodes and peak_nesting36/100, 2MiB stack/16384-chain two controlled syntax failures with no published AST. Matching Hosted C++23 Strict legal scoped C++23 structures compile/link/run0 policy1 3 functions/0 unsafe/0 errors, two exact compile-only lifetime/shared-write rejections CX2004/CX2008. [03A draft](docs/drafts/03A-s02-r2-statement-expression-safety.md); no later typed/native semantic claim.

- [x] Parse distinct if consteval / if ! consteval forms and require compound body; actual new native driver syntax fixture emitted positive and negated AST, rejected unbraced form and explicitly rejected both at pending semantic stage. Edition warning remains to resolve; full clone/semantic/runtime acceptance remains open.
- [x] Immediate-function semantic context, constant evaluation selection, runtime branch lowering and return/cleanup handling with cross-arm goto/case checks. Historical actual native C++23 compile/link/run positive and negative tests passed; later dedicated syntax and runtime regression passes are recorded in the [03A draft](docs/drafts/03A.md). Genuine SDK optional header remains open.

## CXC interpreter and REPL actual driver behavior

- [x] Isolation-built actual cxc-interpreter and cxc-repl sidecars with actual native driver; interpreter_driver_cli.py passed C++29 array/reference/function result 51, C23 argc/argv result 12 (argv1 alpha), REPL default parameter result 10. Scope limited to those tested behaviors; other interpreter/REPL features remain open.

## Native ELF driver behavior

- [x] Actual native_codegen_driver_cli.py: x86-64 and AArch64 ELF64 little-endian relocatable emission with expected public symbol; x86-64 real host C++ link and executable three inputs passed. AArch64 format/symbol only, runtime not executed.

## Native backend/target scoped actual acceptance

- [x] Native driver backendSelection scoped: real freshly linked CXC reports independent backend selection and preserves original plan/help/object/link behavior. Actual backend test, target test and three relevant core driver cases all passed (5/5); old missing metadata evidence retained, hosted alias/full capability not claimed.
- [x] Native driver targetSelection scoped: fresh actual native explicit target validation and selection metadata, invalid target refusal, genuine target/width output and original behavior; 10/10 relevant fresh smoke passed with true native object/link order, dependencies, canonical emit, semantic boundary, JSON facts, plan argv limit, Strict refusal/output identity and telemetry. Docs 03A draft. Hosted frontend and full interpreter/capability acceptance remain open.

## CXC compiler-driver CLI redesign (CX 01.25)

See [compiler driver CLI design](docs/cli-driver-redesign.zh.md) and the approved [detailed driver contract](docs/cli-driver-contract.zh.md). Separate project orchestration from stable C/C++ driver semantics.
- [x] Research and concrete design (actual native driver help, official GCC/Clang/rustc and Cargo/uv/Bun conventions), explicit compatibility mappings and test/sequence contract documented.

- [x] Approved detailed contract: exact legacy option routing, token-value ownership, mode conflicts, output/diagnostic and priority rules, P0.1–P2.3 executable acceptance matrix.
- [ ] P0.1–P0.4: true compile/link/run, preprocess/assembly/syntax-only modes, option-valued `--json`, linker order and no-output plan.
- [ ] P0.5–P0.8: registered help/version/capability/plan routes, selected backend/target/device/runtime clarity and unsupported/missing-value rejection.
- [ ] P1.1–P1.4: explicit emit kinds and facts sidecars via same handlers; actual native outputs, legacy equivalence and incompatible stage rejection.
- [ ] P1.5–P1.7: interpret argv exact boundary, typed entry args and no-execution plan; positive/negative fixtures.
- [ ] P1.8–P1.11: old JSON/exit compatibility, Strict policy preservation, REPL framing and output collision prevention.
  - [x] P1.11 scoped native output identity refusal: test-owned direct/dot-path/symlink/hardlink input aliases protected; original bytes and identity preserved, real independent native object and compile-facts positive controls; actual stable native CXC pass, 03A draft. Not all emit/hosted or filesystem race acceptance.
- [ ] P2.1–P2.3: real CMake/Ninja/Make/xmake driver calls, CX and IDE facts negotiation/dogfooding, supported ABI/target/runtime/device testing; GPU only after CPU readiness.
- [x] Exact-first `cxc plan` route with legacy `--print-plan` JSON equivalence, ordinary `-o --json` literal output, `-Xlinker --json` and `-l` order, missing-value errors, plan+interpret non-execution, `--safety=legacy` alias and invalid-value rejection. Rebuilt native CXC and actual `dev/tests/cli_plan_route.py` passed; combined P0 remains unchecked.
- [x] Five explicit `emit KIND` routes (ast/types/semantics/editor-facts/lowir) through existing native emitters, legacy output/error equivalence, named and group help, JSON editor-facts, literal option-shaped filenames, forwarded value ownership, and conflicting primary modes rejected. Real rebuilt native CXC passed `cli_emit_route.py` and `cli_plan_route.py`; facts sidecar contract and full P1 remain open.
- [x] Actual native CXC plus interpreter sidecar: canonical `interpret`, C++29 typed scalar, C23 literal argv (empty, --json, --), program-name value ownership, legacy pure plan schema `cxc.interpret.plan.v1`, typed/argv and mode conflicts. New `cli_interpret_route.py` plus `cli_emit_route.py`/`cli_plan_route.py` passed after real rebuild. Existing interpreter CLI driver initially 7/8; the isolated strong external declaration/definition merge below now passed 8/8.
- [x] 27A/03B ordinary strong external LowIR declarations/definitions merge across distinct translation units only when type/ABI/effects/metadata exactly match; same-TU repeats, competing definitions, signature/metadata/binding/namespace conflicts rejected. Actual isolated rebuilt interpreter sidecar: existing eight driver cases 8/8, `cli_interpreter_multitu.py` C/C++ both order/argv and positive/negative direct LowIR cases passed. Weak/ODR/internal/local/module general linking stays open.
- [x] 03B/06A native advisory local initialization ordinary switch CFG default/all case edges, bounded literal/target validation. New actual syntax-only typed compile-facts scope and direct graph fixture seven malformed edges pass, indirect unsupported retained. 03B draft; no UB execution or full Strict proof.
- [x] 03B/06A native local-init direct numeric by-value Symbol call bounded types/flags/operands, no local address exposure; actual syntax-only positive/missing diagnostic/four fail-closed controls and direct graph 10 malformed/unsupported pass. 03B draft, not general interprocedural or Strict proof.
- [x] 03B/06A actual native memoryInitialization copy/zero exact placed exclusive local destination offset/extent (incl partial field offset32); native compile facts zero/whole/field/dynamic omission and corrected actual direct fixture negative/unplaced/ambiguous/outside pass. 03B draft, sourceKnown not init proof, no broader Strict.
- [x] 03B/06A copyLifetimeEffects exact local origin/offset/extent sameRange, unknown dynamic/outside preserved. Actual native compile-facts disjoint/identical/dynamic controls and direct unit actual pass, 03B draft. No broader overlap/copyability proof.
- [x] 03B/06A transferOverlap exact proven local intervals only, actual native compile-facts disjoint/identical/unknown dynamic and focused direct partial/malformed controls pass. 03B draft, no general legality/alias proof.
- [x] `--compile-facts FILE` and `--link-facts FILE` canonical aliases, implementation/test/[03B draft](docs/drafts/03B.md) before combined native rebuild, `cli_facts_sidecars.py` + plan/emit/interpret regressions actual pass. Real -fsyntax-only/-c/-S reports and native Linux CPU ELF legacy/canonical links exit42; relative nonexistent aliases, input/primary/depfile collisions reject; JSON/argv ownership retained. No hosted/GPU/all-target proof.

## Bun-inspired documentation, handbook, tutorials and API reference (CX 05.5)

See the [research and joint delivery contract](docs/bun-docs-roadmap.zh.md). Keep CXC compiler documentation independent, bilingual and source-backed; preserve current Mintlify/Pages routes and cross-link the CX project workflow.

- [x] Research actual Bun Docs, quickstart, guides and definition-generated API reference; compare existing CXC `manual/` + `site/` and the actual driver surfaces.
- [ ] P0 05A: bilingual first compilation/plan/emit/interpret tutorials, language/driver/SDK/runtime/Strict handbooks, actual fixture execution, existing links retained.
- [ ] P0 05B: static site Docs/Guides/Reference navigation, searchable symbols/commands, responsive reading, keyboard, code copy and language switch, actual local build and interaction tests.
- [ ] P1 03A/03B/15A/05A: real driver command and option metadata, native/hosted/experimental distinctions, diagnostic/facts/LowIR schemas and versioned protocol reference; existing machine outputs unchanged.
- [ ] P1 05A/07A/33A: generated public LowIR/runtime C++ declaration/module/symbol/overload reference from actual exports and facts, not private internals; exact source links and real examples, unknown coverage marked.
- [ ] P2 04B/05B: compile/link/run/interpret doc fixtures and CX dogfooding, bilingual docs-site CI and versioned preview/stable records; real feature+tests+passing execution per checkbox, no unauthorized publication.
  - [x] Luna docs 03A native lexer/preprocess fixture scoped: actual current CXC positive and negative CLI, captured actual argv/stdout/stderr; source and draft complete.
  - [x] Luna docs 03B typed-facts/LowIR compile-only fixture scoped: actual native JSON facts and negative controls, source and draft complete; no general compiler feature claim.
  - [ ] Luna docs 06A Strict known/unknown fixture: actual current native run fails exit2 requiring hosted C++ frontend, subsequent controls not reached. Source/draft ready; no Strict proof or weakening. Old packaged SDK GCC17-20261213 hosted compatibility probe of initialized-local known-safe compile-only exit0 with actual cxc.safety.v1 report1 function/0 unsafe/0 errors; latest source matching hosted SDK build and exact new gates remain pending. Reusable test and documented prerequisites, no old-version substitution.
  - [x] Luna docs 06B ordinary compile-only object/syntax-rejection control scoped, actual CXC exit0 overall, draft; not Strict semantic evidence.
  - [x] Luna docs 12A ordinary C++ parser positive/syntax negative examples scoped, actual CXC commands pass; not general Cpp2.
  - [x] Luna docs 12B real SDK cppfront plus CXC diagnostic-source mapping fixture scoped, generated source/.cxmap and mapped diagnostic line6 observed; compile-only, source and draft complete.
  - [x] Luna docs 25A CPU/GPU/auto driver plan-only fixture scoped, actual current CXC plan and invalid-device rejection; no GPU code/run or performance claim.

- [x] Bilingual native quickstart/guide/CLI reference and `dev/tests/manual_quickstart_cli.py` read actual EN/ZH fenced source/commands, verified no-output plan, ELF object, LowIR/editor-facts, scalar and literal argv execution. Hosted SDK full link/run not claimed.
- [x] Bilingual Docs/Guides/Reference navigation and source renderer, old /guide/ routes, language links, TOC and searchable category/code-copy markup: actual combined `npm test` produced 34 pages and passed site fixture. Full symbol API index remains open.
- [x] Real Chromium desktop and 390px mobile `site/browser-test.mjs`: keyboard nav/search, actual clipboard copy, language/section retention, responsive menu and keyboard tabs. Actual local browser passes; not deployed.
- [x] Local doc CI stages, workflow and [05B draft](docs/drafts/05B.md), actual 34-page site, real native CXC + interpreter bilingual example tests and Chromium browser checks passed; missing prerequisites reject. GitHub hosted workflow and cross-platform remain open, no deployment.

## Native C++23 explicit-object receiver slices

- [x] Explicit-object syntax marker, first-position/no-default/no-pack constraints, AST rendering and safe semantic rejection of unsupported constructs. Actual rebuilt native CXC passed `native_explicit_object_parse_cli.py`: two valid AST markers, deliberate semantic rejection, and three rejected invalid syntax cases. Full compile/link/run fixture remains pending under the next item.
- [x] Concrete inline non-template same-class reference receiver: actual native CXC relink, ref-only `native_explicit_object_reference_cli.py` compiled ELF and host-linked/run=66, constexpr=59, const/nonconst/rvalue overloads, ordinary function-pointer selection and invocation, scoped negatives rejected; syntax regression also passed. Template/lambda/SDK remain open. SDK now fails at bits/utility.h:436:69; no full SDK acceptance.
- [x] Concrete by-value explicit receiver through dot call, real parameter copy and lifetime cleanup: actual native rebuild and `native_explicit_object_by_value_cli.py` passed constexpr original value preserved and host-linked runtime exactly one tracked copy and destructor. Arrow, implicit-this and deleted-copy invalid cases rejected; ref and syntax regression passed. Template/SDK/general arrow remain open.
- [x] Bounded same-class deduced prefix/postfix `operator++` and `operator--` only: implementation, dedicated native prefix/postfix/decrement CLI tests and [03A draft](docs/drafts/03A.md) before actual incremental native runs. True constexpr and ELF host-link/run value/reference/rvalue, dummy int zero, old/new value and copy/destructor counts passed. Negative wrong receiver, malformed dummy/static/named and out-of-scope forms rejected; existing scoped regressions pass. Actual SDK reaches separate binary compound assignment (`operator+=` at bits/utility.h:341:7); general template explicit-object semantics remain open.
- [x] Bounded constrained template compound-assignment explicit-object context (`+=` and actual per-token `-=,*=,/=,%=,&=,|=,^=,<<=,>>=`) for same-class receiver/integral by-value RHS. Source, dedicated native fixtures and [03A draft](docs/drafts/03A.md) preceded real builds; actual native ELF host execution/constexpr per-token, RHS-before-LHS and copy/destructor, constraint selection/negative/dummy boundaries pass; eight prior execution regressions pass. SDK next actual static multi-argument `operator[]` at bits/utility.h:439:7; no general operator or SDK claim.
- [ ] General template explicit-object member calls, other operators and complete SDK compatibility remain unsupported.

## C++23 multidimensional/pack subscript syntax
- [x] Syntax/AST stage preserves comma-separated and pack-expansion indices in C++23, preserves legacy C++20 comma/parenthesized C++23 behavior, uses actual edition, rejects malformed lists and unsupported semantics before lowering. `native_multi_subscript_parse_cli.py` actual native link and syntax regression pass, five explicit-object/if-consteval regressions pass; corresponding [03A draft](docs/drafts/03A.md) complete. SDK next error `<bit>:41:2` invalid controlling expression; not full SDK support.
- [ ] Multi-argument/operator[] pack semantic resolution, conversion, lifetime and lowering, full standard header integration; tests and draft before compilation.

## Native module intent prerequisite (CX 33A / 05A)
- [x] S02-r2 03A module AST structural ordering and bounded metadata: actual S02-based CXC direct parser unit, module AST CLI, 4096-import boundary and seven distinct source-located structural/resource rejections with no new output/previous output preserved; six real native/GNU P1689 regression pairs pass. [03A draft](docs/drafts/03A.md). No BMI/later semantic claim. Matching Strict namespace acceptance separately.
- [x] S02-r2 Native-first bounded namespace source: actual native CPU structural AST, native ELF object, object-only system link and user exit42; typed LowIR source/CFG/direct call identities and exact uninitialized value:6:12 compile-only diagnostic; malformed namespace/BMI reject without object. Separate mutable scalar verified actual init slot0/computed CFG/lifetime covered-no-findings, while aggregate answer lifetime unsupported. [03A draft](docs/drafts/03A.md). This is not Native Strict or full Core/BMI acceptance.
- [x] S02-r2 03A matching-frontend Strict namespace user gate: nested inline namespace and actual alias/owner legal input compiled, linked and executed exit0; deliberate local reference escape rejected at escape.cpp:6:12 with CX2004 and actual Strict report, no execution. [03A draft](docs/drafts/03A.md). Does not assert module BMI or arbitrary lifetime proof.
- [x] Non-consuming preprocessed token intent probe, source, focused real preprocessor/parser regression and [33A draft](docs/drafts/33A.md) prepared before isolated C++23 compile/link/run. Real interface/import/partition/export prefix, inactive branch, token cursor preserved, original UnsupportedNativeModule gate still rejects. This is syntax observation only; full native module AST/semantic loader/export visibility remains open, no public API identity is fabricated.
- [ ] Native module ownership, imports/exports/reexports and typed public symbols with exact semantic identities, loader and actual consumer tests/drafts.
- [x] Native LP64 Linux target `__SIZE_TYPE__` and `__PTRDIFF_TYPE__`: source, `native_size_type_macros_cli.py`, [03A draft](docs/drafts/03A.md) ready before compile; actual x86-64 and AArch64 ELF target exact unsigned long/long type identity, sizeof assertions and wrong same-width negative pass, `native_has_include_cli.py` regression passes. Other ABIs not claimed; actual SDK advances to undeclared name `optional_ref.h:146:9`.

## Native C++23 temporary reference trait probes and static call operator
- [x] Expose only the two genuinely implemented C++23 temporary-reference traits via native `__has_builtin`. Source, `native_temporary_reference_traits_cli.py`, [03A draft](docs/drafts/03A.md) ready before native build; actual direct/dependent scalar/class/cv/ref and explicit/implicit tests pass; C++20 probe off, three prior probe/ABI regressions passed. SDK proceeded to static member call operator, not full support.
- [x] C++23 native static `operator()` exact tested scope using normal static member semantics: source, `native_static_call_operator_cli.py`, [03A draft](docs/drafts/03A.md) ready before combined real native build. Actual ELF link/run/constexpr object-expression side effects, forwarding template, ordinary function pointer and invalid/old-edition cases pass; explicit-object and consteval regressions pass. SDK now fails `__UINTPTR_TYPE__` at bits/ranges_cmp.h:128:34, no full SDK claim.


## Native C++ preprocessor and ABI prerequisite evidence

- [x] Native C++17/23 `__has_include` uses the genuine native include resolver for direct/computed names, present/missing and logical/malformed cases, does not include contents. Implementation, test source, [03A draft](docs/drafts/03A.md) prepared before actual native rebuild; `native_has_include_cli.py` and `native_has_builtin_cli.py` passed. SDK advances to `__SIZE_TYPE__` target ABI macro error, not complete SDK.
- [x] Native LP64 `__UINTPTR_TYPE__`/`__INTPTR_TYPE__` precise pointer-width role macros; matching source, actual `native_pointer_integer_macros_cli.py`, [03A draft](docs/drafts/03A.md) before combined native build. Actual x86-64 and AArch64 ELF exact signed/unsigned types and wrong same-width negative, actual x86-64 host pointer roundtrip, size/ptrdiff regression PASS. SDK reaches still-unsupported templated explicit-object operator++ semantic gate (`bits/utility.h:317:7`), no full SDK support.
- [x] Native signed-char limit/width and CHAR_BIT roles derived from actual target fundamental size; implementation, test source, [03A draft](docs/drafts/03A.md) ready before native incremental. Actual dual x86-64/AArch64 ELF signed-char type/width/max and enum -128, incorrect unsigned max negative pass; size/ptrdiff and pointer-integer (host runtime) regressions pass. SDK next `<compare>:750:23` `__INT64_TYPE__`; complete SDK remains open.
- [x] Native Linux fixed-width exact signed/unsigned 16/32/64 type roles: implementation, dedicated dual-target ELF exact identity and same-width-wrong-type negative fixture, [03A draft](docs/drafts/03A.md), actual test pass and signed-char/size/ptrdiff/pointer runtime regressions. SDK advances to missing pthread_mutex_timedlock declaration; not complete SDK.

- [x] Explicit native Linux SDK POSIX 2008 opt-in: actual recovered native compiler `native_sdk_posix_profile_cli.py` passed typed pthread timedlock declaration, unconfigured/old/explicit undef negatives and independent X/Open 600; implementation, test and [03A draft](docs/drafts/03A.md) are present. Real SDK optional still fails in `ext/numeric_traits.h:157:41`; no full SDK claim.

- [x] Native x86-64 SysV binary32/binary64/x87 floating precision roles, preserving AArch64 binary128. Source, [03A draft](docs/drafts/03A.md), and `native_floating_numeric_traits_cli.py` ready before actual native relink; exact dual ELF/type/precision/max_digits10 assertions and wrong same-storage format negatives passed. Explicit-profile real SDK optional advances to `compare:726:13`; no full SDK compatibility.
- [x] Explicit local parsed module-source dependency syntax graph: actual C++23 host-link against the rebuilt CXC native engine and `native_module_source_graph_unit.cpp` execution exit 0. Diamond graph, missing/mismatch/duplicates/cycles, unsupported hosted and ordinary native compile gate; [33A draft](docs/drafts/33A.md). Not semantic loader/export visibility.
- [x] Native AST declaration-source provenance index: actual C++23 host-link using rebuilt CXC native engine plus `native_module_declaration_origins_unit.cpp` exit 0. Independent same-name/overloaded declarations, direct/block/ordinary written export intent, re-export non-transfer, unknown/nested and duplicate ownership boundary. [33A draft](docs/drafts/33A.md); not canonical semantic module attachment or typed exports.

- [x] Native Linux floating exponent macro roles distinguish x87 from AArch64 binary128: implementation, [03A draft](docs/drafts/03A.md) and `native_floating_exponent_macros_cli.py` source prepared before actual incremental native build. Both target ELF range/type/format assertions and wrong-exponent negatives passed. Actual explicit-profile SDK optional progresses to `bit:650:14` undeclared; full SDK still open.

- [x] Written module-export negative-only constraint: implementation, actual parsed graph/origin test source and [33A draft](docs/drafts/33A.md) prepared before native relink. `native_module_export_constraint_unit.cpp` linked against native engine and executed exit 0, explicitly rejects written static/unnamed namespace cases, leaves other/nested/unknown cases unresolved. No public/accepted result or module loader claim.

- [x] Native Linux byte-order roles select from target DataLayout, matching AArch64/Wasm existing selectors. Actual native relink and `native_byte_order_macros_cli.py` x64/AArch64 ELF enum/type/equality and wrong-endian negatives pass; [03A draft](docs/drafts/03A.md). Actual SDK optional reaches `limits:953:45`, still open.

- [x] Native target signed fundamental integer maximum macros derive from target width and exact suffix roles; actual dual-target native ELF range/type/sizeof/min/max and same-width wrong-type negative tests passed (`native_fundamental_integer_limits_cli.py`, [03A draft](docs/drafts/03A.md)). Actual SDK optional progresses to `limits:1741:49` undeclared; SDK remains open.

- [x] Native binary floating radix macro within true x87/binary32/binary64 profile, dual-target ELF and typed constant/negative test actual passed (`native_floating_radix_cli.py`, [03A draft](docs/drafts/03A.md)). Optional SDK progresses to limits:1754:57; no full floating support claim.

## Native static subscript call boundary

- [x] C++23 static `operator[]` native single-index bracket call and qualified direct multi-arg function call: implementation, scoped native CLI test and [03A draft](docs/drafts/03A.md) ready before real native build. Actual ELF host runtime base-before-index evaluation, constexpr, template index and ordinary pointer, old-edition/multi-bracket/invalid negatives pass; multi-subscript syntax and nine regression suites pass. Mixed ranking and multi-index bracket semantics remain gated; actual SDK advances to `<compare>:62:20` missing `__SCHAR_MAX__`. No full SDK compatibility.
- [ ] General multi-index/pack-expanded bracket semantics and mixed candidate ranking remain open.

- [x] 12A Cpp2 native scalar core `CPP2_REQUIRES` / `CPP2_REQUIRES_` preserve real constraints: actual cppfront translation and current private-copy CXC C++29 syntax-only accepts true and rejects false, illegal namespace requires rejected; `cpp2_constraint_cli.py`, [12A draft](docs/drafts/12A.md). Does not claim hosted/Strict/ABI/runtime support.

- [x] 12B actual cppfront + native CXC physical source-map unit: generated decl+definition, unmapped synthetic header, negative source line restored by cxmap, #line noninterference, failed translation leaves no pair. [12B draft](docs/drafts/12B.md), `cpp2_physical_source_map_cli.py`; no CX automatic remap/ABI/Strict/runtime claim.
- [x] Native floating capability roles (infinity, quiet NaN, subnormal) guarded by actual target formats; actual dual native ELF tests and constexpr classification/control/negative cases passed (`native_floating_capabilities_cli.py`, [03A draft](docs/drafts/03A.md)). Real SDK optional progresses limits:1722:44.

- [x] Native finite floating min/max/epsilon/denorm typed literals: actual native link and dual-target ELF symbol data checks exact binary32/binary64/x87/binary128, constexpr and wrong-normal negative passed (`native_floating_limit_literals_cli.py`, [03A draft](docs/drafts/03A.md)). Real POSIX-profile SDK optional advances to its own header line1514:7 qualified declarator-id; full SDK remains unverified.

- [x] 27A native driver interpreter-plan and absent companion boundaries: actual native CXC-alone binary test passed six budget forwards, two independent source plans, structured invocation negatives, and honest missing-component refusal. [27A draft](docs/drafts/27A.md), `interpreter_plan_boundary_cli.py`; no actual interpreter execution or budget enforcement claim.

- [x] Native constrained partial-specialization member template qualification uses the enclosing class head (not the inner member head). Actual native incremental build, positive constexpr/host ELF linkage/runtime and wrong outer/inner/unsatisfied call negatives passed (`native_constrained_partial_member_cli.py`, [03A draft](docs/drafts/03A.md)).
- [x] Real packaged SDK <optional> editor-facts with explicit POSIX 2008 profile: current recovered CXC `editor_optional_sdk_cli.py --posix-2008` exit 0; exact byte-ranges for disengaged temporary and nullopt, engaged and foreign optional not falsely classified. Full default/hosted SDK and runtime still open.
- [x] 07A actual SysV x86-64 aggregate interoperability using native CXC objects and separate GNU C++ host harness: mixed INTEGER/SSE register arg/return, memory argument/sret, register exhaustion spill plus following SSE, both call directions and scoped negative controls; [07A draft](docs/drafts/07A.md). No broader nontrivial lifetime/variadic/platform claim.

- [x] 03B actual native optimized LowIR effect boundary: -O2 dead arithmetic/unreachable call removed, volatile load and runtime-dependent calls retained; separately host-linked executable exact results/effect counts across four inputs. [03B draft](docs/drafts/03B.md), `native_lowir_optimizer_effects_cli.py`; not a whole optimizer proof or speed claim.

- [x] 14A OptionalRef.two_calls_cover formal composition model: actual official Lean 4.32.2 lake build, seven guard cases and focused actual axiom dependency check passed; 14A draft. This proves the modeled conditional theorem, not actual C++ correspondence or whole-program safety/performance.
- [x] 10B actual CXC wasm32-unknown-unknown and wasm32-wasip1 C++23/C23 linking-v2 ELF-independent core objects, exact target macro/layout positive and six negatives (including C++ -ffreestanding unsupported); 10B draft. No WASI link/runtime or Preview 2/3.
- [x] 27B native rebuilt companion REPL actual driver script option-shaped filenames, JSONL ownership/arg byte strings, malformed/bounds errors and state continuity test passed (repl_input_boundary_cli.py, 27B draft).
- [x] 27A native source main actual interpret return42, multi-TU shared-program and driver REPL three scoped cases passed. Real SDK packet multitu case still fails uninitialized load at main.c:6:5; keep open.

- [x] 27A interpreter copyobj source-first LowIR contract, destination-first memory_copy: actual rebuilt native companion direct positive preserves source, genuine uninitialized source rejects, real original SDK multi-TU packet returns i32=42 and stdout packet sum = 42, unsupported alternate entry rejects. `interpreter_copy_object_cli.py`, [27A draft](docs/drafts/27A.md). Earlier packet regression failure above fixed, broader pointer/padding/runtime coverage open.

- [x] 06B Strict.EffectComposition modeled frame/revoke composition and final heap evidence: actual official Lean4.32.2 compilation, 14 executable guards, focused axiom check of three new theorems passed ([06B draft](docs/drafts/06B.md)). Conditional model only, not whole safety/actual C++ correspondence.

- [x] 06A actual native CPU local initialization and lifetime scope facts: three focused tests pass, initialized slot clean, uninitialized local advisory exact slot and line, indirect address unsupported not proof; syntax-only, no potential UB executed. `native_strict_lifetime_driver_cli.py`, [06A draft](docs/drafts/06A.md). Not complete Strict enforcement.

- [x] 25B actual CPU stage dispatch validates Device enum, invalid route rejected, explicit unavailable GPU preserves requested route and no CPU fallback/no output, actual CPU/auto classify+CSR results verified (gpu_stage_dispatch_cpu_unit.cpp, 25B draft). No GPU run/codegen/link claim.

- [x] 14B unflagged LowIR possible-bits AND identities: symbolic value-equivalence conditional on sound possible mask; actual Lean 4.32.2 two constructive theorems, 14 guard cases and focused axiom check pass (14B draft). Actual optimizer estimate, poison/CFG/effect/RTL correspondence and speed remain open.

- [x] 25A native CPU typed direct integer literal fact: named scalar parameters and canonical high-bit unsigned / signed direct bit values exact; actual CXC LowIR direct edges, negative pointer/float and unary-temp unresolved cases, host-linked object/runtime, invalid and unavailable explicit device errors passed (native_cpu_shared_ir_cli.py, 25A draft). Unary temp propagation remains unknown; no GPU.

- [x] 06B/14A modeled shared-loan invalidation: two actual Lean4.32.2 theorems for partial and final release, nine guard cases of owner resize/consume/fork/released reference/unsafe grant, focused axiom check passed. Conditional abstract safety model, actual C++ correspondence still open.

- [x] 14A/06B modeled whole-object initialization: actual Lean4.32.2 two theorems same-root store initializes/read and different-root cannot, nine branch/restore/retired/grant guards and focused axiom audit pass. 14A draft; not actual byte/partial/alias/LowIR correspondence.

- [x] 25A bounded native unflagged integer Unary Neg shared constant propagation normalizes modular bits across 8/16/32/64 width, retains flagged/invalid/unknown/float/other unsupported. Actual native rebuild, source CLI linked execution, prior direct scope regression and expanded actual CPU LowIR unit PASS after fixing missing builder include and malformed historical phi fixture (explicit invalid predecessor negative). 25A draft. No GPU runtime/full optimizer proof.

- [x] 03A real packaged SDK variant with explicit POSIX2008/C++29: variant size and alternative types, get lvalue/const reference types and typed index member span; out-of-range alternative actual SDK static assertion rejected. editor_variant_sdk_cli.py, 03A draft. No execution/full SDK claim.
- [ ] Packaged SDK expected fixture source/draft prepared; genuine SDK Concepts 202002 gate required, native reports201907. Do not override feature macro; actual expected support remains open.
- [x] 06B modeled two-candidate moved owner restoration: two real Lean4.32.2 theorems, eight guards and focused axiom check pass; both candidate restores required under modeled valid consume; arbitrary roots, actual frontend aliases/exception/codegen correspondence open. 06B draft.

- [x] 03A P0848R3 prospective destructor selection at complete C++20 class: actual native relink, both declaration-order triviality cases, named-concept stricter winner, real ELF host runtime cleanup counters, no viable/ambiguity/deleted negatives all pass (native_prospective_destructor_cli.py, 03A draft). Other eligible copy/move semantics not proved; keep __cpp_concepts 201907 and expected open.

- [x] 14B implemented-pattern unflagged literal add/sub/mul affine difference conditional bitvector model: actual Lean4.32.2 four theorems,14 guards incl wrap width/different roots/scales and focused axiom audit pass. 14B draft; no actual SSA/flags/poison/codegen correspondence or speed proof.

- [x] 03A P0848R3/CWG2595 scoped constrained special-member trivially_copyable eligibility: actual native rebuilt CLI copy constructor rank/order/different parameter/deleted winner, narrow move/assign trait controls and safe host ELF runtime positive, deleted call negative passed (native_constrained_copy_eligibility_cli.py, 03A draft). Default ctor/ineligible deletion/ABI/full 202002 and expected stay open.

- [x] 03A constrained C++20 non-template default constructor selection: actual native rebuilt CLI both declaration orders, trait/default initialization, named concept subsumption, template fallback, safe real ELF host value/counter and no-viable/ambiguity/deleted negative pass (native_constrained_default_constructor_cli.py, 03A draft). Arbitrary eligible default, implicit ineligible defaulted deletion/ABI/full Concepts202002 still open.

- [x] 14B modeled implemented narrow_truncation unflagged modular add/sub/mul: actual Lean4.32.2 four theorems,14 guards incl widths/carry/borrow/mul, widening/wrong operand and signed overflow distinction, focused axiom audit passed (14B draft). Not actual flags/poison/SSA/codegen/speed correspondence.

- [x] 03A P0848 first-declaration defaulted ineligible constrained copy/move classified deleted: actual native relink and real PMF safe runtime controls, invalid copy address deleted, ignored defaulted-deleted move no matching target, explicit deleted move diagnostic. Prior constrained copy/default CLI regressions actual passed. No full Concepts202002/expected/ABI claim.

- [x] 06B modeled moved-owner retirement vs explicit protocol close: 3 actual Lean4.32.2 theorems,13 guard cases incl Strict/Verified/conditional move,loan release,post-retire use, explicit Protocol.checkClosed and focused axiom audit pass. 06B draft. Not C++ destructor body/ABI/exception extraction proof.

- [x] 03A P0848 [class.temporary] constrained eligible trivial copy/move call boundary: actual native analyzer+lower relink, direct/indirect arguments and direct/sret return, distinct-param negative and real host-linked x64 runtime all pass (native_constrained_copy_call_cli.py, 03A draft). Not full ABI/variadic/expected/Concepts202002.

- [x] 03A P0848 eligible default-constructor class property: actual native compiler rebuild and native_eligible_default_constructor_trait_cli.py exit 0 (ELIGIBLE_DEFAULT_TRAIT_PASS); constrained default-argument signatures, stronger/deleted controls, eligibility vs expression ambiguity and safe host runtime. Corresponding 03A draft complete; no Concepts202002/expected claim.
- [x] 03A outer friend constraint names enclosing static constexpr member initializer with direct outer template dependencies: actual native relink, native_outer_friend_constexpr_member_cli.py and previous expression-placeholder regression exit0; fixed/own-only/definition controls, exact three negatives; transitive/qualified/inherited remain open.
- [x] 03A C++20 inherited nonempty eligible copy/move class property: actual native relink, native_inherited_copy_existence_cli.py plus prior constrained copy existence and inherited deleted destructor regressions pass. Ordinary all-deleted/assignment-only controls and base/member, 03A draft. Pre-C++20 GNU path unchanged; no whole macro.
- [x] 03A inherited selected deleted destructor prevents C++20 enclosing trivially copyable: actual native relink, native_inherited_constrained_deleted_dtor_cli.py and prior eligible copy existence regression exit0, base/member/array and ordinary deleted controls, safe host and hard negative, 03A draft. No whole macro claim.
- [x] 03A outer friend unresolved decltype/value expression placeholders follow direct outer names at original scope: actual native relink, native_outer_friend_expression_placeholder_cli.py and prior dependent member regression exit0, own/fixed controls and four hard negatives. Source/test/03A draft; transitive expression mapping still open.
- [x] 03A outer constrained friend dependent-member qualifier identity via T::type, Box<T>::type and nested member: actual native relink, native_outer_friend_dependent_member_cli.py and prior class arguments regression exit0, own/fixed positives and four exact negatives. Source/test/03A draft; dependent expression/decltype still open.
- [x] 03A outer friend class-template type argument dependency through aliases/parameters/nested/packs: actual native relink, native_outer_friend_class_arguments_cli.py and indirect prior regression both pass; own/fixed controls and exact hard negatives; 03A draft. Dependent values/decltype remain open.
- [x] 03A outer friend sizeof-pack constrained template definition dependency: actual native rebuild, native_outer_friend_sizeof_pack_cli.py and prior indirect constraint CLI pass; own/local pack controls, direct outer type/value pack negatives, 03A draft. No complete Concepts macro.
- [x] 03A indirect outer friend constraint via named alias or parameter canonical enclosing type and pointer/ref/array composition: actual native relink, native_indirect_outer_friend_constraint_cli.py and prior direct outer friend regression exit0; own/fixed aliases valid and four hard declaration negatives, 03A draft. Other dependent graphs still open.
- [x] 03A direct outer-dependent constrained own-template friend must be definition (trailing/head/template-parameter constraint): actual native relink, native_outer_constrained_friend_template_cli.py and prior non-template friend regression pass, valid own-only/definition and hard negatives. Source/test/03A draft; indirect alias/parameter/sizeof-pack dependence remains open.
- [x] 03A non-template friend trailing requires must be definition independently of truth: actual native relink and native_constrained_friend_definition_cli.py pass, exact satisfied/unsatisfied/nondependent hard negatives, positive hidden friend ADL and template friend declaration controls safe native runtime. Source/test/03A draft; outer-dependent own-template friend declaration separate.
- [x] 03A implicit virtual overridden member/destructor cannot have trailing requires-clause: actual native relink, native_constrained_virtual_override_cli.py six exact negatives and positive host runtime, prior prospective destructor CLI regression pass; source/test/03A draft, no complete Concepts macro.
- [x] 03A C++20 unevaluated class ellipsis requirements respect copy/selected destructor access/deletion, no unintended ODR demand: actual native relink, native_ellipsis_unevaluated_requirements_cli.py and prior native_ellipsis_destructor_access_cli.py exit0, valid safe host and decltype/constraint negatives, 03A draft. No full macro or universal ABI.
- [x] 03A P0848 nonempty eligible copy/move set needed for trivially copyable with any constrained special member: actual native relink and native_constrained_copy_existence_cli.py pass, selected deleted dtor and constrained copy eligibility regression both pass, safe host/negative controls and 03A draft. Full Concepts macro remains open.
- [x] 03A P0848 selected deleted constrained prospective destructor must not yield trivially copyable: actual native relink, native_constrained_deleted_destructor_trait_cli.py safe runtime and selected deleted negatives, real prior constrained copy eligibility and prospective destructor regression pass. Source/test/03A draft complete; no full feature macro.
- [x] 03A requires-expression known empty invalid unary fold substitution: actual native rebuild and native_requires_empty_fold_cli.py exit0; nonempty/empty left/right, binary/unary identities, nonaddable and fallback safe host counter, hard-negative cases retained. Source/test/03A draft; no full Concepts macro acceptance.
- [x] 03A C++20 canonical normalization/subsumption scoped fixture: eight actual precise overload choices and three ambiguity negatives on native ELF (prior cxc-named-constrained), shared atoms/maps and folds, 03A draft; no complete Concepts202002 claim.
- [x] 03A named constrained direct non-template member explicit instantiation: actual native relink and native_named_constrained_instantiation_cli.py, distinct specialization bodies, valid two-TU extern suppression, exact unsatisfied declaration/definition negatives, prior constrained class regression pass. Multiple satisfied case explicitly unsupported, not standard invalidity; no full Concepts202002.
- [x] 03A constrained direct non-template class explicit-instantiation members respect satisfied constraints: actual native relink, LowIR selected true/false definitions and host runtime counter, selected-invalid negative, native_constrained_class_instantiation_cli.py and prospective destructor regression both pass, 03A draft. Named explicit function / extern template and full Concepts202002 remain open.
- [x] 03A P0848 constrained noneligible first-defaulted default constructor deletion: actual native relink and real instantiated graph Make-target pass, reverse satisfaction, default-argument signatures and deleted stronger blocker, prior eligible-default trait CLI regression pass. Source/test/03A draft complete; full Concepts202002 remains open.
- [x] 03A P0848 nonselected defaulted prospective destructor deletion: actual native rebuild and SyntaxUnit/Analyzer engine graph test exit 0, both declaration orders, selected and nonselected flags, deleted/ordinary controls; source/test/03A draft complete.
- [x] 03A evaluated ellipsis selected destructor access/deletion: actual native relink and native_ellipsis_destructor_access_cli.py exit 0, safe host controls and inaccessible/deleted negatives; source/test/03A draft complete.
- [x] 03A evaluated ellipsis caller temporary cleanup: actual native relink and native_ellipsis_caller_cleanup_cli.py exit 0, normal lvalue/prvalue/function pointer, trivial/nontrivial and thrown-int unwind counts; source/test/03A draft complete, no universal vararg ABI or complete Concepts202002 claim.
- [x] 03A P0848 prospective destructor named/class explicit instantiation: actual native relink, selected strong/weak both orders precise LowIR call counts, unselected body skipped, selected invalid-body rejected and actual ELF host cleanup count pass (native_prospective_destructor_instantiation_cli.py, 03A draft). Other constraint member instantiation and complete Concepts202002 still open.

## Recovery note

The cloud workspace was reset. The source, test and documentation deltas above were restored from persisted tested patches; no historical tests were rerun solely for recovery. This file repositions persisting tested roadmap deltas whose original neighboring headings were absent. It does not claim the original commit history was restored. Earlier incomplete prerequisites are still open. User waived the DAPO training run; other requested native/GPU features remain independent and no DAPO run is required.

- [x] 06B modeled transport destination permission: actual Lean 4.32.2 four constructive theorems, 14 guards and axiom audit pass, corresponding source/test/draft complete; no C++ capture correspondence or runtime concurrency guarantee.

- [x] 14B modeled unsigned interval range: actual Lean 4.32.2 four constructive theorems, 15 guards, focused audit pass; conditional sound range premises, no full optimization correctness.

- [x] 14B modeled strength-reduction scaled counter: actual Lean 4.32.2 three value theorems, 14 guards and focused audit pass; fixed stride/factor/offset unflagged same width only, no compiler correspondence.

- [x] 14B modeled signed nonnegative power-of-two division remainder: actual two Lean theorems, 16 guards and focused audit pass conditional on both MSBs false and exact divisor; no CFG/flags/target correspondence.

- [x] 14A actual native CXC tested signed nonnegative division/remainder optimizer scope: CPU Linux C++23 -O2 LowIR UShr4/And15 and actual CXC object linked with host fixture, 11 safe runtime cases pass, native_lowir_tested_division_cli.py and 14A draft. No whole optimizer claim.

- [x] 14A actual native affine difference fixture: unsigned same-root/equal-scale 32/64 bit folded to constants; actual CXC native -O2 LowIR/object and 21 safe runtime cases pass, differing root/scale controls and 14A draft. No exclusive pass attribution.

- [x] 14A actual native arithmetic narrowing fixture: four U32 LowIR patterns, no corresponding U64 arithmetic, 38 safe runtime values all pass Linux native C++23 -O2; source/test/14A draft, no whole optimization proof.

- [x] 14A real native possible-bits masks: six expected LowIR simplifications and 43 safe runtime values on actual native ELF, shift/partial/zext/signed-extension controls; source/test/14A draft. No baseline or full optimizer correspondence.

- [x] 14A actual native scaled counter: literal factor13 LowIR I64 PHI/add13, no multiply, volatile store retained; seven safe complete buffer actual runtime patterns pass, source/test/14A draft. No full correspondence or speed baseline.

- [x] 14A actual native unsigned range O3 fixture: bounded add nowrap vs wrapping unflagged add, volatile stores, 146 data elements and four guards matched independent oracle in safe native ELF. Source/test/14A draft, no whole range-inference proof.

- [x] 14A real native memory forwarding fixture: direct/field forwarding, may-alias and unknown mutation plus volatile boundaries; five LowIR assertions and seven safe runtime cases actual CXC ELF + host link passed; test/14A draft complete. No whole optimizer proof.

- [x] 14A actual native select boundary fixture: safe add/XOR select, guarded division/load/external call remains branch, 14 safe native ELF runtime cases and 14A draft; no full optimizer proof.

- [x] 14A actual native aggregate copy/zero field alias: CXC LowIR removes known-zero load, retains writes and potential mutation load, six safe runtime cases all four fields and self/distinct assignment pass. Source/test/14A draft, no whole proof.

- [x] 14A actual native dynamic edge facts O3 fixture: contradictory zero/signed inequalities eliminate impossible calls; marker and merged two predecessor effects retained; 11 safe runtime cases and 14A draft, no global optimizer proof.

- [x] 14A actual native tail recursion fixture: direct/accumulative phi loops and preserved recursive ancestor slot control; 13 safe native ELF runs and 14A draft pass. No full optimizer proof.

- [x] 14A actual native loop invariant motion O2: one U32 multiply before PHI loop, stores retained and guarded division remains; seven complete safe runtime buffers and guard cells pass. Source/test/14A draft; no whole optimization proof.

- [x] 14A native floor remainder correction, 3 LowIR mask forms and 54 safe literal signed runtime values; actual ELF and 14A draft.
- [x] 14A native bounded return table, signed/unsigned clusters with holes and preserved side effects; actual LowIR generated table and 35 safe runtime values; 14A draft.

- [x] 14A compatible mixed-bit masked test merging: actual new native relink, native_lowir_test_merging_cli.py five single-compare bodies and 86 safe runtime values pass, overlap conflict/union controls. Source/test/14A draft complete; no measured build-speed/whole optimizer claim.

- [x] 14A actual native copy-snapshot lifetime: direct scalarization or one valid direct copy, preserve values before later source mutation, actual ELF six complete runtime objects pass. Source/test/14A draft; no whole optimizer proof.

- [x] 14A real native bounded pointer distance: same-root bounded sign-extended variants remove address arithmetic, full-width control retains pointer subtraction, 28 safe array/one-past runtime distances pass. Source/test/14A draft; no global proof.

- [x] 03A P0848 constrained union prospective destructor controls: selected defaulted trivial/copyable variant, user-provided nontrivial branch and deleted nontrivial variant; actual native ELF runtime cleanup once and invalid deleted call rejection, precise fixture and 03A draft. No full macro claim.

- [x] 14A real native floating conditional min/max: strict F32/F64 branchless lane operations, inclusive signed-zero control remains non-lane; actual native ELF 36 exact result-bit values with finite/inf/quiet NaN payloads pass, 14A draft. No fenv/signaling or whole proof.

- [x] 03A P0848 constrained selected subobject copy/assignment propagation through base/member: actual native traits + ELF payload/copy/assignment counters and selected deleted base/member negative pass; fixture and 03A draft; no whole macro.

- [x] 14A actual native guarded sqrt math O2: fast unary plus guarded domain fallback, known nonnegative no fallback, 19 safe value/errno cases including signed zero/Inf/qNaN; actual host libm MATH_ERRNO, 14A draft. No fenv/signaling claim.

- [x] 14A actual native guarded constant power O2 four F64/F32 mul/div with libm fallback and 23 safe value/errno checks including overflow/underflow/signed poles, 14A draft. No fenv/general rounding proof.

- [x] 14A actual native scalar abs/fabs masks and integer arithmetic no libcall, 26 safe runtime/bit values (negative zero, quiet NaN payload, subnormal, finite and signed max magnitude, no unrepresentable minima), 14A draft. No full math ABI/fenv proof.

- [x] 03A P0848 all-deleted inherited copy/move native call ABI: actual two separate native CXC caller/callee object TUs, indirect parameter/sret for all deleted and direct eligible control, host scalar runner passed plus rejected explicit copy. Mixed GCC class ABI was observed incompatible and is not accepted. Source/test/03A draft complete; no full macro.
- [x] 03A native immediate consteval overlapping empty class member lowering: skip only representation copy after validated ConstValue; actual native relink, minimal payload/negative and real packaged SDK span typed facts/LowIR/runtime/negative pass. 03A draft; no full Concepts macro.
- [x] 03A real packaged SDK std::optional<int> native constexpr/runtime, guarded access, constrained emplace, copy/reset/assignment/nullopt and invalid no-arg negative pass on new cxc-immediate-round; 03A draft. No whole SDK/macro claim.
- [x] 03A packaged SDK std::variant<int,long> native constexpr/runtime construction/get_if/transition/emplace/unary visit, invalid alternative static assertion; actual cxc-trunc-high-bits ELF pass, 03A draft. No multi-variant/whole SDK claim.
- [x] 03A non-template operator constraints use existing viability gate after arity; actual C++20 operator viability positive/negative and real C++23 packaged SDK pair reference-proxy constexpr/native runtime and const-value rejection pass on fresh CXC. 03A draft, no whole Concepts macro.
- [x] 03A C++23 differing-cv mixed ref member overload correspondence: actual new language fixture positive/negative, constexpr/native rank pass, earlier dialect/same-cv conflict retained. 03A draft. Real SDK ranges iota remains blocked at next dependent typename context; no umbrella claim.
- [x] 03A nested out-of-class class-body owner-specifier context isolated, C++20/23 dependent alias implicit typename minimal actual pass and real packaged C++23 ranges bounded iota native runtime pass. 03A draft, earlier/block/value diagnostics retained. No whole ranges or feature macro claim.
- [x] 03A friend-introduced class template associated constraint rebinding uses original lexical bindings, actual new CXC minimal single/pack and before/after declarations native runtime/negative pass; SDK zip remains pending next static assertion. 03A draft, no macro.
- [x] 03A P0892 declared conditional explicit deduction guide AST/parser/sema selection, actual fresh native constructors/conversions and declared guide positive/negative native passes. Synthesized guide and feature macro separate pending, C++23 SDK zip not yet accepted. 03A draft.
- [x] 03A synthesized conditional explicit deduction guide class/constructor lexical depths and candidate conversion filter, actual fresh native synthesized + declared + ctor/conversion positives/negatives PASS. 03A draft; feature macro/SDK zip separately pending.
- [x] 03A P0892 conditional explicit immediate-context substitution preserves SFINAE failure and viable alternative, actual new native substitution + synthesized/declared/ctor-conversion regressions all pass. 03A draft; macro/SDK zip separately pending.
- [x] 03A P0892 feature test macro __cpp_conditional_explicit=201806L C++20+ only after actual semantic fixtures incl copy-list and SFINAE; fresh native macro dialect and copy-list tests PASS. Actual packaged C++23 SDK bounded ranges zip native test separately PASS. Concepts macro unchanged; no all ranges claim. 03A draft.
- [x] 03A packaged SDK C++23 bounded zip_transform actual native constexpr/runtime, unequal-range shortest length, random-access/index/lazy source update and invalid callable negative pass. 03A draft; no all ranges claim.
- [x] 03A ordered structural constraints equivalence stops when left structure differs, avoids instantiating irrelevant constrained alias suffix; actual native minimal valid/redecl/negative and real packaged SDK C++23 bounded filter/transform native runtime PASS. 03A draft; not general subsumption/all ranges.
- [x] 03A original dependent requires context + nondependent bare variable-template hard diagnostic, actual new language scalar/template disjunction/conjunction/negative/native runtime PASS and real packaged SDK bounded take/drop PASS, 03A draft. No whole Concepts/ranges claim.
- [x] 03A real packaged C++23 SDK bounded reverse and enumerate separate actual native constexpr/runtime fixtures pass: mutation/index/empty/composition/invalid scalar controls. 03A draft; no whole ranges claim.
- [x] 03A real packaged C++23 SDK bounded chunk view actual constexpr and native runtime pass (groups2/2/1, mutation/oversized bounds/empty/invalid scalar). 03A draft, no whole ranges claim.
- [x] 03A actual C++23 P2280R4 unknown references, size-only array, ignored scalar and fixed nonvirtual constant member call, live runtime, unknown read/pointer/address rejection PASS. 03A draft, no macro.
- [x] 03A actual C++23 P2448/P2242 scoped relaxed constexpr lambda declarations, nonliteral param/result, skipped runtime local, native branches/constexpr and selected runtime-in-constant rejection PASS. 03A draft, no broad eligibility or macro claim.
- [x] 03A actual C++23 lambda-local static constexpr eligibility, explicit/inferred lambdas, skipped mutable static, native branches and selected invalid mutable/parameter initializer PASS. 03A draft; no broad TLS/nonliteral/macro claim.
- [x] 03A actual C++23 P2448R2 scoped user-provided constexpr destructor, runtime body/member effects, valid constexpr local, selected runtime-only destruction and direct/indirect virtual-base rejection PASS. 03A draft; no broader literal/macro/old dialect claim.
- [x] 03A actual C++23 P2448R2 explicitly defaulted constexpr destructor, native nested member effects, valid constexpr destruction and selected runtime-only/direct-indirect virtual-base negative controls PASS. 03A draft, implicit/user-provided/macro unclaimed.
- [x] 03A actual C++23 P2448R2 explicitly defaulted constexpr default/copy/move constructor, native member effects, constexpr controls, selected nonconstexpr and direct/indirect virtual-base rejection PASS. 03A draft, destructor/macro unclaimed.
- [x] 03A actual C++23 P2448R2 explicitly defaulted constexpr copy/move assignment, native member effects and returned reference, trivial constexpr and nonconstexpr selected rejection PASS. 03A draft, no constructor/destructor/macro claim.
- [x] 03A actual C++23 P2448R2 scoped relaxed constexpr declarations, nonliteral params/results and runtime constructors/delegation, constant invalid/virtual-base controls native PASS. 03A draft, no other declaration categories/earlier dialect/macro claim.
- [x] 03A actual C++23 P2242R3 relaxed constexpr body, runtime nonliteral object/goto skipped on constant path, native both branches and selected constant-invalid controls PASS. 03A draft; no macro.
- [x] 03A actual C++23 P2437R1 #warning literal nonexpansion, inactive groups, native/runtime continuing, -Werror and -w/error controls PASS. 03A draft; no macro/older dialect claim.
- [x] 03A actual C++23 P2334R1 elifdef/elifndef defined/undefined/empty, name not expanded, first true, inactive nested and malformed rejection native PASS. 03A draft; no macro change.
- [x] 03A actual C++23 P2360R0 alias init-statement if/else/switch/ordinary/range-for scope, shadowing, constexpr/native and rejection outside scope or nonalias directives PASS. 03A draft; generic init/attributes/macro unclaimed.
- [x] 03A actual C++23 P2266R3 simpler implicit move eligible return operand, reference/decltype(auto)/class conversion, native/constexpr and negative lvalue fallback PASS. 03A draft; older dialect/throw/co_return/macro unclaimed.
- [x] 03A actual C++23 CWG2518/P2593R1 deferred false static_assert, uninstantiated templates/discarded branch, constexpr/native positive and instantiated/non-template rejection PASS. 03A draft; no macro/other dialect claim.
- [x] 03A actual C++23 P0330R8 size suffix literals LP64 signed/unsigned permutations, base boundaries/digit separators and invalid suffix rejection native PASS. 03A draft, no other ABI/macro.
- [x] 03A actual C++23 P2647R1 block static constexpr recorded constant values, pointer identity/aggregate/array/const integral and negative mutable/dynamic controls actual native/constexpr PASS; 03A draft, no TLS/lambda/general macro claim.
- [x] 03A actual C++23 P0849R8 typed functional auto(x)/auto{x} decay-copy, scalar/class explicit copy, array/function decay, constexpr/native and four negative controls PASS after native relink; 03A draft, no broad constant-folding/macro claim.
- [x] 03A actual C++20 ordinary/conditional explicit copy constructors, direct/list and explicit(false) implicit copy/argument, constexpr/native, invalid true/ordinary explicit copy rejection PASS. 03A draft; no CWG3234 eligibility/triviality claim.
- [x] 03A actual packaged C++23 SDK filesystem UTF-8/UTF-32 valid scalar conversion through SDK libstdc++, exact 2/3/4-byte and roundtrip, invalid input type rejected PASS. 03A draft; no malformed/locale/OS encoding claim.
- [x] 03A actual packaged C++23 SDK filesystem lexical path operations through SDK libstdc++, normalize/relative/components/composition/empty and unrelated constructor rejection PASS. 03A draft; no filesystem I/O/platform claim.
- [x] 03A actual packaged C++23 SDK cmath asinh/acosh/atanh finite valid domains for float/double/integral, numerical reference, round-trip and unrelated rejection PASS. 03A draft; no constexpr/long double/special values claim.
- [x] 03A actual packaged C++23 SDK cmath ilogb finite nonzero float/double/int, negative exponent and sign symmetry, invalid unrelated type actual libm/native PASS, 03A draft; no special/subnormal/long double or constexpr claim.
- [x] 03A actual packaged C++23 SDK bounded stride, nondivisible lengths, random access, selected mutable refs, oversized positive step, empty, constexpr/native and scalar rejection PASS. 03A draft.
- [x] 03A actual packaged C++23 SDK bounded chunk_by predicate grouping, bidirectional traversal, mutable references, singleton/empty, constexpr/native and invalid predicate/range PASS, 03A draft.
- [x] 03A actual packaged C++23 SDK bounded repeat and unbounded traversed only through finite take; size/reference traits, empty, constexpr and invalid count rejection PASS, 03A draft.
- [x] 03A actual packaged C++23 SDK bounded adjacent_transform, value/reference returns, lazy mutation, empty, constexpr/native and invalid range/callable rejection PASS. 03A draft; no full library claim.
- [x] 03A actual packaged C++23 SDK bounded views::adjacent<2/3/5> overlapping writable windows, short/empty inputs, constexpr/native and scalar rejection PASS. 03A draft; no complete range/macro claim.
- [x] 03A actual packaged C++23 SDK optional monadic transform/and_then/or_else, callback laziness and const lvalue, constexpr/native scalar runtime, invalid nonoptional result rejection PASS. 03A draft; no complete library/macro claim.

- [x] 14A actual native bit recurrence table O3: normal/inverted distinct generated table, below-min control no table, 48 safe unsigned runtime cases and 14A draft. No whole optimizer proof.
- [x] 14A actual native integer successive quotient fusion O2: div15/udiv15/udiv56, width-limit controls, 60 safe native runtime values; corresponding LowIR fixture and draft. Not a whole optimizer proof.
- [x] 14A native unsigned alignment ceil quotient/remainder optimization: exact nonzero constant power-of-two same dividend/divisor or low-bit mask; actual new CXC default optimized LowIR four add/mask bodies and 47 native runtime values pass; mismatched controls. 14A draft; no speed ratio or broader proof.
- [x] 14A native retained-bit truncation: constant OR/XOR touching only discarded bits removed in unmasked_truncation; actual new default LowIR three eliminated bodies and 40 native runtime values pass, low-bit/widen/mixed controls. 14A draft; no wider field-step proof.
- [x] 14A actual literal arithmetic shift sign copies folding redundant trunc/sign-extension: new native default LowIR three reduced bodies and 31 runtime values pass, short/logical controls. 14A draft; no variable-shift/full proof.

- [x] 14B Conditional BitVec compatible literal masked equality intersection / inequality union actual Lean 4.32.2 two theorems, 12 guards and focused axiom audit PASS (14B draft). Optimizer premises, SSA/poison/flags/machine code and speed not proved.

- [x] 03A actual C++23 P1102R2 omitted empty lambda parentheses for ordinary qualifiers, trailing type and mutable capture, constexpr/native/invalid syntax PASS. 03A draft, static/generic/attribute and macro unclaimed.

- [x] 03A actual C++23 P2290R3 delimited numeric escapes, hex/octal delimiters, Unicode scalar UTF8/UTF16 code units, constexpr/native and invalid digit/surrogate/range controls PASS; 03A draft; no macro.

- [x] 03A actual C++23 P2071R2 named Unicode escapes, known ASCII/Greek/supplementary scalars, UTF8/UTF16 exact code units, Greek identifier UCN equivalence, constexpr/native and invalid names PASS. 03A draft, no macro/normalization/name-alias completeness claim.

- [x] 03A actual C++23 P2513R4 char8_t UTF8 literal char/unsigned-char array compatibility, bounds/NUL/zero pad/braced, constexpr/native writable local, signed char/short bound/implicit pointer reject PASS. Draft, no macro.

- [x] 03A actual C++23 P2468R2 scoped plain unconstrained same-owner matching inequality suppresses rewritten/reversed equality candidates, direct/mismatched/member/namespace/deleted negatives native/constexpr PASS. 03A draft, broader correspondence/macro unclaimed.

- [x] 03A actual C++23 P2324R2 terminal compound labels, named/stacked/case/default, native/constexpr and invalid context/cross-init controls PASS. 03A draft, no generalized goto lifetime/macro claim.

- [x] 03A actual packaged C++23 bit byteswap integral 8/16/32/64 signed and unsigned, bit reversal/roundtrip native/constexpr and floating/enum rejection PASS. 03A draft, no macro.
- [x] 03A actual packaged C++23 std::deque prepend_range, append_range, insert_range ordering, random access, return iterator and invalid element reject native SDK PASS; 03A draft, no macro.
- [x] 03A actual packaged C++23 unordered_map insert_range preserves existing key and element address, lookup and invalid range rejection, actual native SDK PASS; 03A draft, no macro.
- [x] 03A actual packaged C++23 forward_list prepend_range/insert_range_after, original node address stability, returned iterator, ordered traversal and incompatible element rejection native SDK PASS; 03A draft, no macro.
- [x] 03A actual packaged C++23 recursive ranges::to nested vector, independent storage/source mutation, pipeline/empty/constexpr allocation and invalid view target reject native SDK PASS; 03A draft, no macro.
- [x] 03A actual named same-owner sole dependent reference explicit-object receiver runtime/constexpr and scoped existing reference/prefix/postfix/decrement/add_assign/compound/by-value regressions plus parse 9/9 PASS on newly linked combined CXC; 03A draft; no generic macro uplift.
- [x] 03A actual packaged std::initializer_list current-instantiation list CTAD direct/copy-list/pack/homogeneous controls and invalid mixed/empty plus ordinary list constructor native/constexpr PASS; 03A draft, scoped.
- [x] 03A actual isolated SDK patch16 on installed mdspan header copy plus freshly linked CXC compiles real extents/layout mappings and scalar ELF/constexpr fixture PASS; 03A draft, not full SDK source preparation or multidimensional dereference.
- [ ] 03A genuine packaged bind_back SDK macro gate still rejects fresh compiler, no macro override or full bind_back claim.
- [x] 03A actual rank-one mdspan direct access fixture source/draft ready, new named receiver/CTAD compiler with isolated patch16 fails generic lambda enclosing function pack fold at mdspan:3178; no indexing runtime claim. Fresh actual combined CXC plus isolated installed header patch16 rank-one indexing, alias and negative compile fixture PASS; not full SDK assembly.
- [x] 03A enclosing function parameter pack default-captured by generic lambda fold actual old compiler fails v type-name-as-value, own lambda NTTP pack positive and invalid controls pass; narrow scope source/test/draft ready, actual new relink pending. Fresh actual CXC native generic lambda fixture PASS; scoped grammar/semantic only.
- [x] 03A actual packaged C++23 ranges::to template-only vector deduction int/long, direct/pipe owned storage/native constexpr and invalid view target reject PASS; 03A draft, no macro.
- [x] 03A actual packaged C++23 ranges::to map template-only type deduction pair<int,long>, ordered lookup/pipeline and source mutation independence, invalid view target reject native SDK PASS; 03A draft, no macro.
- [x] 03A actual packaged C++23 ranges::find_last forward-only iterator branch, last duplicate suffix/mutation/missing/nonborrowed dangling trait and input-only rejection native SDK PASS; 03A draft, no macro.
- [x] 03A actual packaged C++23 shift_left/right forward-only list algorithms, returned valid retained interval and moved values, input-only rejection native SDK PASS; 03A draft, no macro.
- [ ] 03A/03B and all related A/B activities: real unit and applicable instrumentation acceptance as delivery plan (12:39); prior tested scope remains evidence, not implicit instrumentation pass.
- [x] 03A actual packaged C++23 ranges::starts_with/ends_with unit and test-local counted predicate instrumentation, ordered comparison count, early mismatch/empty prefix/suffix offset, constexpr/native and invalid predicates PASS (03A draft), no macro.
- [x] 03A actual packaged C++23 fold_left/right/left_first runtime unit+counted callback instrumentation, exact visits and accumulators, empty no callback, constexpr and invalid callable rejection native SDK PASS (03A draft), no macro.
- [x] 03A actual C++23 out_ptr/inout_ptr unit and stateful deleter instrumentation three allocs three deletes (2 custom+1 C), replacement/unchanged exact lifetime and incompatible type compile reject native SDK PASS (03A draft), no macro.
- [x] 03A actual C++23 allocate_at_least unit and custom allocator instrumentation member vs fallback, matching construct/destroy/deallocate counts, constexpr/runtime + invalid allocator rejection SDK PASS (03A draft), no macro.
- [x] 03A actual C++23 move_only_function unit and moved/destroyed/live/callback lifecycle instrumentation across wrap/move/reset/replace, no invalid empty call, actual negatives compile reject; native SDK PASS (03A draft), no macro.
- [x] 03A actual native C++23 find_last_if projection/predicate unit+instrumentation, WG21 P1223R3/draft alg.find.last contract, actual five calls/last match/empty zero and invalid callable rejection PASS; 03A draft, no universal order or macro claim.
- [x] 03A researched WG21 P2302R4 and alg.contains/alg.search, actual C++23 contains_subrange unit+instrumented overlapping five pairs, absent within bound and empty zero, constexpr/runtime invalid predicate reject native SDK PASS (03A draft), no universal order/macro.
- [x] 03A researched WG21 P2443R0 and range.chunk.by.view, actual C++23 chunk_by unit+predicate cached begin trace construction0/first2/repeat no extra/next pairs exact/last singleton, constexpr/native and invalid inputs reject PASS (03A draft), no macro.
- [x] 03A researched WG21 P2321R2 and range.zip.transform.iterator, actual C++23 zip_transform constexpr/native unit and probe zero construct/begin/increment calls, repeated deref exact, shorter end, invalid callable reject SDK PASS (03A draft), no macro.
- [x] 03A researched WG21 P2321R2 and adjacent.transform.iterator actual width3 overlapping windows, unit+lazy callback instrumentation zero construct/inc, exact deref/index triples, constexpr/runtime and invalid inputs reject PASS (03A draft), no macro.
- [x] 03A researched WG21 P2446R2 and range.as.rvalue.view actual move-only test-local instrumented lifecycle, zero premature moves, exactly three consumed moves/live0/destruct6, constexpr/native invalid nonrange reject SDK PASS (03A draft), no macro.
- [x] 03A official draft numeric.iota, actual C++23 ranges::iota unit+operation trace exactly ordered three assignment/increment pairs and final result, empty zero, constexpr/runtime invalid output reject SDK PASS (03A draft), no macro.
- [x] 03A researched range.repeat.view/iterator, actual C++23 repeat_view unit+storage lifecycle probe one lvalue copy, three aliases of owned const storage, zero iteration copies/moves/destructs, final two destructions, constexpr/runtime immobile compile rejection SDK PASS (03A draft), no macro.
- [x] 03A researched func.invoke/func.require std::invoke_r user-defined conversion and void discard unit+actual invocation/conversion ordered trace, noexcept/constexpr/runtime, invalid nonconvertible reject SDK PASS (03A draft), no macro.
- [x] 03A researched optional.monadic, actual C++23 optional rvalue and_then move-only unit+instrumentation one move, engaged moved-from source, empty zero and two destructions, constexpr/runtime and invalid result reject SDK PASS (03A draft), no macro.
- [x] 03A researched alg.shift, actual C++23 ranges shift noncopyable assignment unit+instrumentation low-to-high/high-to-low exact three pairs, zero/length no ops and const reject, constexpr/native SDK PASS (03A draft), discarded values unspecified.
- [x] 03A official range.enumerate.iterator, actual C++23 enumerate iter_move index/source identity and explicit move-only consumption unit+instrument ordered exactly once, moved-from/invalid nonrange constexpr/runtime SDK PASS (03A draft), no macro.
- [x] 03A official range.slide.view/iterator actual forward-only unsized slide cache unit+instrumented initial2 increments, repeated begin no extra, outer advances2 valid windows/short empty cached, constexpr/runtime invalid nonrange reject SDK PASS (03A draft).

- [x] 03A: C++23 packaged SDK forward cartesian_product carry and empty-factor unit+instrumentation native compile/link/run PASS with stable CXC, six inner and two outer increments, documented official [range.cartesian.iterator]; no broader ranges completion claim.

- [x] 03A: C++23 packaged SDK join_with forward iterator with empty inner range and two separator traversals, actual native unit/operation instrumentation PASS, official range.join.with.iterator draft; no full ranges claim.

- [x] 03A / PA31–32: actual packaged SDK random minstd_rand and discard_block_engine recurrence, discard/copy/reseed state unit+instrumentation native PASS; official rand.predef/rand.adapt.disc draft complete, no entire header/runtime claim.

- [x] 03A / PA31 and PA32: actual SDK source_location point of use, default arguments, aggregate member, runtime branches and constexpr with presumed files/lines, actual native unit+capture instrumentation PASS; official support.srcloc.cons draft; no full PA claim.

- [x] 03A / PA31/32: actual packaged SDK C++20 atomic<char8_t> exchange/CAS/fetch and single-thread load/store operation instrumentation PASS; official atomics types operations draft, no concurrency guarantee.

- [x] 03A / PA31–32: actual SDK C++20 coroutine promise/await/frame lifecycle completed and cancellation path, native unit+ordered real lifecycle instrumentation PASS; official coroutine standard draft, no invalid-resume/concurrency/whole PA claim.

- [x] 03A / PA31–32: real C++20 SDK constexpr allocator/construct_at/destroy_at lifetime, noncopyable owned elements, addresses/ordered values/live counter and deallocate, negative unfreed constant allocation rejected; actual native unit+instrumentation PASS, official allocator/expr.const draft.

- [x] 03A / PA31–32 named constexpr vector/algorithm sort+push_back, actual C++20 SDK native unit and comparator/capacity/lifetime instrumentation PASS, constexpr bounds rejection; official alg.sort/vector.capacity/modifiers draft, no full PA claim.

- [x] 03A / PA31–32 named C++20 standard compare category and defaulted spaceship, actual native mixed category short-circuit ordered traces/constexpr/negative PASS; official class.spaceship/cmp.common draft; no whole PA claim.

- [x] 03A / PA31–32 named C++20 standard concepts: real SDK constrained-overload ordering and exact signed/unsigned/bool/fallback traces including constexpr/runtime and private base/signed negative PASS; standard concepts.arithmetic/temp.constr.order draft, no macro uplift or full PA.

- [x] 03A / PA31–32 named exception construction and native exception_ptr propagation, actual derived payload/catch/rethrow and final lifetime instrumentation PASS; official propagation/except draft, no whole assignment claim.

- [x] 03A / PA31–32 named hosted ostreambuf iterator and iostream native symbol smoke, actual four byte writes/flush and injected EOF failure state trace PASS, official streambuf/ostream draft, no whole PA claim.

- [x] 03A / PA31–32 named hosted getline and istream EOF, real native input streambuf consumed five bytes exact order, empty line/unterminated last line/eof/fail and const destination negative PASS; official string.io/streambuf draft.

- [x] 03A / PA31–32 named hosted forward_as_tuple and contained virtual-base get native, actual reference category/zero early move/one owned move/addresses and destructor order trace PASS; tuple.creation/tuple.elem official draft, no whole assignment claim.

- [x] 03A / PA31–32 named const unordered_map find/string-int native, actual bounded hash/equality collision probes, mapped address identity/miss/no mutation and const negative PASS; official unordered requirements draft, no performance/whole PA claim.

- [x] 03A / PA31–32 named hosted mt19937 engine native actual standard 10000th value, state and counter across twist/copy/reset/invalid parameter, unit+real engine instrumentation PASS; official rand.predef/req.eng, no benchmark/crypto/full PA.

- [x] 03A / PA31–32 named hosted recursive std::function native ABI, actual captured recursive string length/order and short-circuit and owner clear/bad_function_call trace PASS, official func.wrap.func.inv draft.

- [x] 03A: same-class sole named deduced explicit-object by-value receiver, actual fresh native compile/run and constexpr copy/lifetime instrumentation, deleted-copy/arrow/implicit negative and exact named/ref/by-value/compound/prefix regression PASS; official P0847 draft. General template calls remain incomplete.

- [x] 03A / PA31 named hosted std::bind member pointer invocation public SDK equivalent, actual fresh CXC native unit/constexpr/two-call order and lvalue/reference wrapper lifecycle probe PASS, official func.bind.bind draft; no private libc++ compatibility.

- [x] 03A / PA31 named unordered_map reference_wrapper<const type_info> hash/equal invocation, actual fresh CXC hit/miss/duplicate and real scoped hash/equality counters/negative PASS; official refwrap/typeid/unordered draft, no full RTTI claim.

- [x] 03A / PA32 named hosted basic_iostream move assignment native link, actual fresh CXC buffer identities retained and fill/gcount exchange without I/O, counted independent read/write after assignment and copy negative PASS; official iostream.assign/istream.assign draft.

- [x] 03A / PA31–32 named hosted ostringstream tellp/str/vtable native, actual position trace/overwrite/append/fail recovery/independent snapshots and const negative PASS, official ostream.seeks draft; no broad iostream claim.

- [x] 03A / PA31–32 named hosted fstream/ofstream runtime, actual ordinary owned temporary binary file bytes, append/reopen/EOF/fail/gcount/seek/close and independent file bytes native PASS; official standard filebuf/ifstream/ofstream draft, no whole PA.

- [x] 03A / PA31–32 named coroutine deleted parameter move/actual frame lifetime, fresh native complete/abandon/allocator-null event traces10/8/4 and negative deleted move PASS, official coroutine standard draft.

- [x] 03A / PA32 bounded symmetric coroutine transfer actual fresh native3/4 transfers ordered traces/live guard destruction and negative await_suspend PASS, official expr.await/coroutine.handle.resumption draft; no 200001 transfer stack stress or full original scope claim.

- [x] 03A / PA32 exact original 700-hosted-coroutine-symmetric-transfer.t.1 unmodified source in owned temp, actual fresh CXC native compile/link/run exit0 with original 200001 transfer counter and both destroy states; detailed unit probe separately actual, official coroutine ref draft. No timing baseline or arbitrary constant stack claim.

- [x] 03A / PA32 exact original 700-hosted-coroutine-exception-resumption.t.1 unmodified actual fresh CXC compile/link/run exit0, original Guard live-count four cases suspension/catch/throwing await_suspend/rethrow into promise/abandon cleanup, official coroutine draft; no full PA claim.

- [x] 03A / PA32 exact original 700-hosted-coroutine-exception-startup.t.1 unmodified actual native fresh CXC compile/link/run exit0, seven real startup failure cleanup stages and initial await_resume promise handling; official coroutine spec draft, no whole PA.

- [x] 03A / PA32 exact original 700-hosted-extern-const-cross-tu-link-smoke: original two translation units and header, actual packaged SDK joint link/run exit0 with direct/accessor output hh newline; primary basic.link draft and runner, no full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-internal-string-literal-link-smoke: original two TUs actual compile, packaged SDK joint link/run exit0, strcmp payload equals0; primary lex.string/cstring.syn draft, no literal pooling or full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-imported-global-got-load-link-smoke: original two TUs/header native compile, original canonical data relocation predicate and packaged SDK link/run exit0, g+1==8; primary basic.link/ELF draft, no specific opcode or full relocation/PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-pcrel-data-reloc-link-smoke.t.1: native object original canonical data_any g 1/branch_call g 0 predicate, actual packaged SDK link/run exit0 g+1==8, primary GABI draft; no exact opcode/full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-unreachable-inline-callee-link-smoke.t.1: original native compile, packaged SDK link/run exit0, root-path reference-captured callback and hosted container behavior; unreachable error not executed, primary lambda.capture/basic.def.odr draft. No full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-std-function-recursive-lambda-abi-link-smoke.t.1: native compile, packaged SDK link/run exit0, original exact stdout6 newline, primary func.wrap.func.inv/lambda.capture draft; no full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-tuple-contained-vbase-get-runtime-smoke.t.1: native compile/package SDK link/run exit0 virtual base7, const tuple5, tie ordering and string reference identity; original runner and primary tuple.elem/rel draft. No full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-ostringstream-tellp-runtime-smoke.t.1: native compile/package SDK link/run exit0, initial streampos(0), primary ostream.seeks draft; no full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-iostream-runtime-symbol-link-smoke.t.1: actual native compile/package SDK link/run exit0 exact eof newline, primary ostream.manip draft; no flush count/full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-inline-header-odr-link-smoke: actual original two TU/header compile/link/run exit0 and independent supplemental both original probes true; harness typo corrected before success, primary dcl.inline draft. No full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-ofstream-file-runtime-smoke.t.1: native compile/package SDK link/run authentic Linux /dev/null and insertion x, stream true, primary ofstream.cons/ostream.inserters.character draft. No persisted byte/close/full PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-coroutine-frame-lifetimes.t.1: original C++20 -fno-exceptions native compile/package SDK link/run exit0 all seven branches resumed11/abandoned23 alloc3/free2/live zero, primary dcl.fct.def.coroutine draft; no entire PA32 claim.

- [x] 03A / PA32 exact original 700-hosted-header-inline-unemitted-callee-signature.t.1 and header original native compile/link/run exit0; separate original-next invocation via base stringbuf a,b,EOF, harness first failure retained, primary dcl.inline/streambuf.pub.get draft; no full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-initlist-element-partial-unwind.t.1 native SDK compile/link/run exit0 fourth constructor throws and live count zero, primary dcl.init.list/except.ctor draft; no overall exception conformance or full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-initlist-backing-array-unwind.t.1 native SDK compile/link/run exit0 live zero for seven injection thresholds (not necessarily all throw due elision); primary dcl.init.list/except.ctor draft; no full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-initializer-list-member-array-lifetime.t.1 actual SDK native link/run exit0 scope live2 then zero; primary dcl.init.list draft, no expired access/full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-range-for-over-initializer-list-prvalue.t.1 native SDK compile/link/run exit0 sum3, primary stmt.ranged/dcl.init.list draft; no full lifetime/PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-pack-expansion-initializer-list.t.1 native SDK compile/link/run exit0 sum10, primary temp.variadic/dcl.init.list draft; no full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-nested-braced-list-deduction.t.1 native SDK compile/link/run exit0 nested list fold123, primary temp.deduct.call draft; no broad deduction or full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-valarray-const-slice-return-type.t.1 native SDK compile/link/run exit0 const valarray slice materializes size2; primary valarray.sub draft, no other proxy semantics/full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-unordered-map-string-int-link-smoke.t.1 native SDK compile/link/run exit0 string key insertion mapped7 iterator, primary unord.map.elem draft; no collision/full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-unordered-set-pointer-link-smoke.t.1 native compile/original canonical entry predicate/SDK link/run exit0 valid local pointer insertion count1; primary unord.req.general/unord.hash draft, no full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-typeid-cv-array.t.1 native SDK compile/link/run exit0 both RTTI equality array cv comparisons, primary expr.typeid/basic.type.qualifier draft; no general RTTI ABI or full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-typeid-constant.t.1 native SDK compile/link/run exit0 constexpr pointer/ref four runtime comparisons exact stdout 1 1 1 1; [expr.typeid]/[type.info]/Itanium RTTI draft, current ABI only.

- [x] 03A / PA32 exact original 600-hosted-typeid-qualified-type-name.t.1 native SDK compile/link/run exit0 namespace ordinary/template specialization vs int inequalities, primary expr.typeid/type.info draft; no full RTTI ABI claim.

- [x] 03A / PA32 exact original 600-hosted-make-exception-ptr-runtime-error-rtti.t.1 native SDK compile/link/run exit0 actual std::exception make_exception_ptr/rethrow and matching const std::exception& handler; primary propagation draft, no subtype/payload/alloc-failure claim.

- [x] 03A / PA32 exact original 600-hosted-secondary-vtable-dynamic-cast-link-smoke.t.1 native SDK compile/link/run exit0 sibling public cross-cast from std::exception reference succeeds stdout1; primary expr.dynamic.cast draft, no exact offset/broad ABI claim.

- [x] 03A / PA32 exact original 600-hosted-local-vtable-symbol-link-smoke.t.1 actual native SDK compile/link/run stdout7, original out-of-line virtual call/destructor; primary class.virtual/Itanium draft, no general layout claim.

- [x] 03A / PA32 exact original 600-hosted-std-vector-pair-abi-link-smoke original two TUs/shared header native SDK link/run exit0 default/explicit allocator and size1 first1 second2; primary vector.cons/Itanium draft, no mixed ABI/full PA32 claim.

- [x] 03A / PA32 exact original 600-hosted-template-angle-vector-pair-substitution-link-smoke original two TUs/header native SDK link/run exit0 mixed ref/pointer/default vs explicit allocator, vector size1/payload1,2/output end1; primary temp.arg.general/Itanium draft, no broad ABI claim.
- [x] 03A / PA32 exact original 700-explicit-instantiation-declaration-keeps-inline-members: actual native two C++11 consumers ELF64, real original external instantiation provider host link, GNU nm six predicates (noninline size undefined / inline cmp and dtor weak), actual output 42 20 13 and exit0; bad signature compile-only reject, WG21 temp.explicit draft. No full PA32 or hosted claim.

- [x] 03A / PA32 exact original 600-hosted-local-lambda-std-function-link-smoke.t.1 native original three canonical symbol definitions and SDK link/run exit0 stdout12; primary func.wrap.func.inv/GCC/Itanium draft, no full ABI claim.

- [x] P0 03A/01A scoped native Make dependency selection: actual -M/-MM/-MQ/-MP/-MMD, conditional -D, changed generated leaf, include search order, system filtering, dedup, missing include and real ELF object/depfile; exact direct CLI fixture passes and draft complete. P1689 and module facts remain open.

- [x] P0.5 and scoped P0.6/P0.7: actual native driver help routes, stable text/JSON version and CPU compile-only plan, no output or linker, malformed sentinel syntax-only rejection, explicit unsupported shared runtime rejection. Real CLI regression and draft passed; capability schema, complete target resolution and parent routes remain open.

- [x] P0.2 native scope: actual -E/-P macro expansion and stdout/file equality, -S named assembly, syntax-only valid and undeclared-name rejection, -c genuine ELF64 object; exact filesystem outputs and primary docs, actual CLI passed. Hosted and parent P0.1–4 remain open.

- [x] Scoped P0.3/P0.4 native object input: literal --json output genuine ELF64; canonical/legacy link plans equal, opaque -Xlinker --json and ordered/reversed libraries, missing operand rejection and no plan artifacts. Actual CLI regression and draft passed; real runtime library linking remains open.

- [x] P0.1 and scoped P0.4 actual native object compile/separate link/run with genuine ELF result42, ordinary host-link -L/-l and internal explicit archives forward order result42, reverse unresolved symbol/no output, actual three CLI probes and primary draft. No hosted/ABI parent claim.

- [x] Scoped P1.1/P1.2 native emit: actual AST/types/semantics two-TU order/identity, canonical/legacy equivalence, unknown-name rejection across semantic stages, JSON/process exit parity, one-TU editor facts and two-TU refusal, no unintended ELF. Real fixture and draft; broader emit/Strict/hosted parent remains open.

- [x] Scoped P1.8 native compile JSON: real UTF-8 raw bytes/length parity, genuine undeclared-name failure status/streams/no object, explicit compile-facts typed cxc.lowir-facts.v1 + actual ELF and diagnosticFacts null/native status; source, CLI tests, real output and draft pass. No base64/hosted/Strict parent claim.

- [x] Scoped P1.5/P1.7 interpretation plan: actual existing driver exact 256/257 owned argv boundary, Unicode/empty/literal options and ordered argument pairs, canonical/legacy equality, isolated frontend standard, no program lowering/execution/artifacts. Component absent explicitly reported; typed execution remains open.

- [x] Scoped P1.9: native driver Strict/Verified aliases, portable/report implication and contradictory policy reject existing hosted prerequisite/explicit conflict; real ordinary valid syntax positive, JSON driver-error/exit and no outputs/facts. No native Strict enforcement or hosted proof.

- [x] 03A / PA31 exact original using-declaration same-entity roundtrip and distinct-entity negative: actual current native CXC ELF64, one undefined C-linkage function and one defined pointer anchor, no bridge symbol, host-provider link/run exact pointer identity and call result42 exit0; original conflicting signature syntax-only exit1 at 7:1. Unit, real object/runtime instrumentation, source and 03A draft complete; no full PA31 or hosted frontend claim.

- [x] 03A / PA31 exact original explicit-id trailing pack deduction and index out-of-range negative: actual current native CXC ELF64 and GNU nm weak select<0u,int> specialization, genuine linked use() result1; original invalid index compile-only static assertion at line4:3 exit1. Initial diagnostic message probe failure retained; native user text remains missing. Source, unit/real object+runtime instrumentation and 03A draft complete; no general deduction, hosted or full PA31 claim.

- [x] 03A / PA31 exact original reentrant-result SFINAE: original C++11 syntax-only accepted current native CXC; supplemental ELF64 actual GNU nm fallback and member symbols, linked native member identity/value42 and fallback17 exit0. No-fallback blocked insertion compile-only rejects line2:30, no execution. Source, unit/actual symbol+runtime instrumentation and 03A draft complete; no general recursive-template termination, full PA31 or hosted claim.

- [x] 03A / PA31 exact original dependent function-type partial specialization and bool-value aliases: native C++11 original passes, actual ELF64 GNU nm distinct false/true overloads and long argument, linked runtime values17/29/42 exit0; mismatched specialization reference compile-only exit1 line2:21. Source, unit/actual object+runtime instrumentation and 03A draft complete; no generalized partial-specialization, full PA31 or hosted claim.
