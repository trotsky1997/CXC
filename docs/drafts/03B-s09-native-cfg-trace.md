# S09 Native typed source → LowIR/CFG and initialization work (draft)

Scope: the PA8/PA10 procedural scalar LowIR path with actual Native CXC frontend, validated unoptimized blocks/terminators and typed local initialization facts. Not class/object ABI, machine-code implementation, GPU execution, or all Strict safety.

The concrete work fixture is one control-flow function with 256 sequential diamonds and 70 scalar slots, plus a bool parameter. At least one fact in each 64-bit initialization partition stays possibly uninitialized but unread across the whole chain, until a final store kills it. Every emitted branch and typed scalar load/store is examined, and the genuine reader/validator/writer round-trip must preserve the actual typed CFG, not simply produce a file. A second source unit has a switch, loop back edge and continue-to-loop target. A hand-authored valid scalar phi provides a separate reader oracle. Missing branch target and missing phi predecessor fail closed (fresh/existing output cases).

The independent Native Strict positive uses `-fsyntax-only` to force actual source checks, lowering, structural validator and real scalar initialization solver without machine-code generation. The negative with an uninitialized read after a late merge and the 1,025-slot capacity rejection use the normal strict compile command; they must fail before publishing an object. The latter exceeds the existing 16×64 partition cap and must not materialize solver graphs. No invalid program is executed. Source diagnostics, report acceptance/coverage, actual initialized functions and partitions are asserted. Source proof and reader structural validation are deliberately distinct.

Counters report physical layout blocks/instructions once per function; actual solver graph nodes/edges including per-partition seed and layout; actual CPU node/edge transfer work and synchronous rounds. Work is measured by the producer, not merely a product of graph size and a guessed iteration count. The trace captures actual monotonic elapsed for each invocation and actual emitter/reader phase clocks. If the current full synchronous sweeps show concrete redundant work, investigate only the current CPU path, preserve the exact synchronous-round/failure contract, use the same workload for necessary actual revalidation, and retain both measurements. No unrelated baseline, speculative optimization or GPU use.

```sh
python3 dev/tests/native_s09_cfg_trace_cli.py --compiler /path/to/cxc --lowir /path/to/lowir --strace "$(command -v strace)" --audit-log /tmp/s09-exec.log
```

Both executables must be the actual source-built S09 products; no foreign compiler or reader is accepted in the process audit. Cloud ptrace restrictions may require `--without-process-audit` instead, which does not establish process purity.

References: [Clang dataflow analysis introduction](https://clang.llvm.org/docs/DataFlowAnalysisIntro.html), [LLVM IR structural/basic-block and phi semantics](https://llvm.org/docs/LangRef.html), and CXC's own LowIR PA8 and PA10 course contracts. The LLVM documentation is background regarding CFG/dominance, not a substitute for the actual CXC LowIR grammar or validator.

Observed actual-stage results: pending the unique shared build.

