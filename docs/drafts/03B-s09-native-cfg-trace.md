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

## Initial actual S09 measurement

All eight independent invocations passed after aligning the reader's actual diagnostic format. The genuine emitted and re-read graph had 788 physical blocks, 1,047 terminator edges and 1,581 instructions across two source units. Lowering's block creation counter was 786 (two implicit entry blocks excluded); roundtrip counted all 788 and the same 1,581 instructions, preserving the typed graph. 256 diamond branches, 260 actual loads and 515 stores in the flow body. Valid phi accepted, dangling block rejected at dangling.lowir:3, missing phi predecessor at bad-phi.lowir:11, existing output unchanged. Actual emitter elapsed 17.860180 ms (front/lower/write 8.92752/2.12839/1.56144 ms); reader 6.746533 ms (parse/validate/write 2.78626/0.222905/1.38901 ms).

| Strict invocation | graph nodes / edges | synchronous round sum | actual node evaluations | actual edge reads | monotonic elapsed |
|---|---:|---:|---:|---:|---:|
| initialized (accepted, two partitions) | 3,096 / 3,606 | 2,056 | 3,182,688 | 3,706,968 | 80.780203 ms |
| unsafe merge (rejected, two partitions) | 3,094 / 3,606 | 2,060 | 3,186,820 | 3,714,180 | 78.157867 ms |
| 1,025-slot cap (rejected before solver) | 0 / 0 | 0 | 0 | 0 | 20.551607 ms |

Unsafe read: source 330:10 CXN1003 x69, no object. Resource rejection: source 1:1 CXN0001 work budget; existing object bytes preserved and zero graph work (structural validation still completed).

This demonstrates a concrete redundant CPU physical-sweep cost rather than merely a predicted inefficiency. The initial code evaluates every node in every synchronous round; the actual positive has 3,096 nodes but 3,182,688 transfers. The scoped optimization is a sparse synchronous active frontier deduplicating affected successors after each round, evaluating from the previous round's values before committing. It retains the logical round count, final unchanged sweep and fail-closed maximum-round semantics. The final gate pins the original graph sizes and logical round sums and caps actual physical work proportional to the same observed graph. Separate producer counters include queue/index dispatch costs: actual scheduling node steps (initial enqueue, index/cursor accounting, active dequeue, changed commit, new successor enqueue) and scheduling edge steps (reverse-index edge passes and changed predecessor dispatch). The sum of transfers, incoming edge reads and scheduling steps is bounded; no hidden scheduling-cost omission. No change to the source workload, safety scope, GPU implementation or budget.

## Final exact-stage actual S09 results

All eight independent cases passed again on the actual newly linked sparse-CPU CXC and unchanged source-built LowIR reader. Same C++ and IR input sources as the measured initial run; only regression expectations and the producer implementation changed. The emitted and roundtripped graph remained exactly 788 blocks, 1,047 edges, 1,581 instructions; 2 source units/functions and 75 scalar slots, same branch/load/store counts. Valid phi and both exact malformed-IR diagnostics remained unchanged. Final emitter elapsed 13.650025 ms (front/lower/write 7.21137/1.05137/1.42452 ms), reader 6.622165 ms (parse/validate/write 2.61084/0.223664/1.36605 ms).

| Strict invocation | graph nodes / edges | synchronous round sum | physical node transfers | incoming edge reads | schedule node steps | schedule edge steps | inclusive measured work | monotonic elapsed |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| initialized, before | 3096/3606 | 2056 | 3,182,688 | 3,706,968 | 0 (no queue) | 0 (no queue) | 6,889,656 | 80.780203 ms |
| initialized, after | 3096/3606 | 2056 | 6,174 | 7,196 | 21,620 | 10,802 | 45,792 | 20.485609 ms |
| unsafe merge, before | 3094/3606 | 2060 | 3,186,820 | 3,714,180 | 0 (no queue) | 0 (no queue) | 6,901,000 | 78.157867 ms |
| unsafe merge, after | 3094/3606 | 2060 | 6,177 | 7,202 | 21,627 | 10,807 | 45,813 | 18.986237 ms |
| 1,025-slot cap, after | 0/0 | 0 | 0 | 0 | 0 | 0 | 0 | 18.467803 ms |

The initialized case retained 772 physical blocks and 1,547 instructions, two partitions, one initialized/checked function and actual successful structural validator. The physical transfer count fell 99.8060%, and inclusive counted work (including the new queue/index overhead) fell 99.3354%, about 150.46 times fewer counted operations. Observed monotonic elapsed for this exact positive fell 74.6403% (about 3.94 times faster), and the unsafe-merge negative elapsed fell 75.7078%. Both are single measurements from necessary real regression executions under the cloud environment, not a general benchmark result. The unsafe merge retained 772 physical blocks, 1,546 instructions, unchanged round count and exact CXN1003 x69 at 330:10, with no output. The resource cap still rejects at 1:1 before any partition/solver allocation, preserves the existing output and publishes only truthful safety diagnostics.

Raw initial and final exact-test receipts retained, including the earlier reader diagnostic-format correction. Cloud process audit was explicitly not observed; the separate independent WSL audit is required for that claim.

