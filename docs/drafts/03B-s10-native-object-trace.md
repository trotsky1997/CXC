# S10 Native class/object layout, value semantics and field proof trace (draft)

Scope: currently selected Native C++23 class model where actual typed LowIR, ordinary concrete objects and scoped direct scalar-field Strict proof are supported. This is not general machine-code/ABI/SDK/RTTI runtime support, nor all C++ object lifetimes under Strict.

- The independent layout workload uses 512 same-type potentially-overlapping empty members, a distinct empty type and an integer payload. Every same-type member offset is asserted using the actual compiler, with repeated canonical size/alignment requests through an alias. Distinct empty and payload can occupy different-type shared offsets; same-type member identity remains distinct. A separate mixed-alignment case checks holes and first available offsets, not merely final size. Actual class layout cache requests/builds/hits, member/base work, empty-subobject placement and table probes are emitted by the real producer.
- Original PA11 impossible-size class shape is rejected without allocation/execution; an ambiguous inherited member is rejected on the actual semantic source, retaining a prior output or leaving none.
- Concrete object model: a constexpr trace records constructor order 1,2 followed by reverse destructor order 2,1 (exact 1221). A derived-to-base slice and known dynamic virtual selection yield an independent exact constexpr value (756). The same class source is forced through the ordinary actual typed LowIR emitter, including explicit virtual dispatch, class field projections and a genuine runtime dynamic-cast declaration. The source-built LowIR reader validates the output and canonical round-trip. The dynamic-cast helper is a real typed runtime dependency, not a fake runtime.
- Runtime uses the existing Native CXC and internal linker for explicitly nonthrowing, no-RTTI ordinary class operations. A real executable checks constructor/destructor effects, copy independence, base slicing and dynamic virtual selection, returns 42. No foreign toolchain or broader runtime claim. RTTI itself is separately typed, not claimed executed in the no-RTTI program.
- Native Strict independent direct trivial scalar aggregate of 70 fields, only accessed fields initialized, demonstrates actual physical scalar-field partition and true branch merge; the missing false-edge store fails before object output. A polymorphic unknown/unsupported class proof also fails; never execute a rejected program.

References: WG21 draft [class](https://eel.is/c++draft/class), [lifetime](https://eel.is/c++draft/basic.life), [no_unique_address](https://eel.is/c++draft/dcl.attr.nouniqueaddr), [object identity](https://eel.is/c++draft/intro.object), [Itanium class layout](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#class-types). The layout assertions target the current compiler's Linux class-layout implementation, not a claim that every C++ platform gives the same member offsets.

```sh
python3 dev/tests/native_s10_object_trace_cli.py --compiler /path/to/cxc --lowir /path/to/lowir --strace "$(command -v strace)" --audit-log /tmp/s10-exec.log
```

The real CXC, real source-built LowIR reader and only the generated runnable program are admitted in their respective audited invocations. If ptrace is prohibited, use `--without-process-audit` rather than infer purity. Each real invocation records monotonic elapsed and available producer phases, with graph/layout work counters; any measured redundant work must motivate a specific necessary improvement and same-workload revalidation. No unrelated baseline or preemptive optimization.

## Initial actual S10 observations

The real initial layout workload passed every exact offset, size and mixed-alignment assertion. Actual 2,583 complete-class layout requests / 2,581 hits / two misses, four completed class layouts, 520 dependency/member visits, 1,033 constant evaluations. **131,852 actual conflict candidate checks and 170,369 table slot inspections**, but direct-root candidate work was uncharged (layout_work_steps=0). Initial elapsed 32.471722 ms, parse/analyze/print 19.5872/9.00796/0.020331 ms. This concrete repeated-offset scan and missing direct-candidate work charge justify a narrowly scoped same-class contiguous empty-prefix hint keyed by placement context/stride, with actual collision check at the selected offset and invalidation when class, ordinary layout, or alignment differs. The source's mixed alignment hole case remains unchanged. The final fixture also adds an alternating-type compile-only budget negative that prevents the contiguous hint and exercises the real direct-candidate cap. No original unbounded budget run.

Resource size overflow correctly rejected at size-overflow.cpp:4:16 (class size reaches 2^60); ambiguous base rejected at ambiguous-base.cpp:2:22. Typed object LowIR actual 12 lowered definitions, 186 instructions, two virtual tables/slots, 124 layout requests/122 hits, 8 virtual-slot requests/6 hits/2 builds, two constant evaluations (145 steps), elapsed 5.622747 ms. Actual reader validated all 186 instructions and exact canonical text; 13 function records include declared runtime helper. Real source-built Native nonthrowing no-RTTI object runtime compiled, internal-linked and actually exited 42 (ordinary compile 7.292766 ms, internal link 2.796677 ms, execution .823987 ms). RTTI typed dependency is not claimed executed.

Initial Strict 70-field positive falsely refused at field-init.cpp:75:3; actual emitted LowIR stores typed i32 into the proven byte field projection of an obj<280x4> local at offsets 0 and 276. Source proof had one checked layout/lifetime and four member accesses, but no physical initialization graph. Real root was rejecting LowIR's typed load/store flag; final fix must accept only that known flag while retaining exact region/type/width and all-use/escape restrictions. The exact IR/rejection receipt is retained. Initial stage was not fully accepted.

## Final actual S10 results

The final exact independent runner passed all 12 invocations (including the genuine executable's expected exit 42). The class-size, ambiguity, budget and safety refusals did not publish incorrect output. Cloud ptrace was explicitly unavailable; no observed process-audit claim here.

### Same-source layout improvement and actual cap

| Actual observation | Class layout requests / hits / misses / builds | Empty conflict candidate checks | Real table slot inspections | Direct work charged | Monotonic elapsed (ms) | Producer analysis (ms) |
|---|---|---:|---:|---:|---:|---:|
| Initial | 2583/2581/2/4 | 131,852 | 170,369 | 0 | 32.471722 | 9.00796 |
| First corrected | 2583/2581/2/4 | 525 | 2,071 | 525 | 31.271809 | 6.00542 |
| Final passing | 2583/2581/2/4 | 525 | 2,064 | 525 | 31.801192 | 6.4723 |

All 520 member/dependency visits, 1,033 constant evaluations, 5,153 interpreter steps, exact 512 offsets, distinct-type overlap and mixed alignment hole stayed correct. Actual conflict checks fell 99.6018%; real table probes fell 98.7885% in the final run (address-dependent table probe counts are observations, not bit-for-bit expected counts). The actual same-source analysis elapsed observations fell 33.33% and 28.15%, and monotonic invocation elapsed fell 3.70% and 2.06%, respectively. This is necessary single-run actual measurement, not a generalized compilation benchmark.

The new alternating-type layout resource case deliberately does not reuse the contiguous hint. Actual final 1,048,576 charged steps, 1,048,577 attempted conflict checks, 1,345,364 table probes, diagnostic layout-budget.cpp:1054:20, preserved pre-existing output. Elapsed 69.914104 ms. First corrected receipt matched the charged budget/diagnostic. No unbounded pre-fix run was performed. Existing class-size cap and ambiguous-base diagnostics remained exact (4:16 and 2:22).

### Actual object execution and Strict coverage boundaries

Typed ordinary LowIR remained 12 lowered definitions, 186 instructions, 8 additional created blocks, 23 slots, 2 vtables, 8 virtual-slot requests / 6 hits / 2 actual builds, 124 class layout requests / 122 hits / 2 misses, actual constant evaluations 2 and 145 steps. Final elapsed 5.966055 ms (front/lower/write 1.70238/0.634347/0.438893 ms). Real standalone reader validated 20 physical blocks including definition entry blocks, 13 function records including the external runtime helper, 186 instructions and 10,429 input bytes; exact canonical text equality. Elapsed 4.350266 ms. This is true RTTI typed lowering with real dependency, not execution of the RTTI helper.

Real nonthrowing native object program explicitly compiled with -fno-exceptions -fno-rtti, genuine internal linker and execution returned 42. Constructor/destructor side effects, copy independence, base slicing and virtual dispatch all checked. Final actual compile/link/run elapsed 8.553922/4.772755/1.238008 ms. No external runtime shim, no claim of exception-handling/RTTI runtime or external ABI coverage.

After accepting only the actual typed memory flag and retaining exact region/type/width and use/escape checks, flat-field positive passed with actual 70 physical regions, two initialization partitions, one initialized source/lowered function, one read/three stores and validated LowIR, zero errors and unsafe=0. Actual 40 graph nodes and 40 edges, 34 logical rounds, 78 physical node transfers/80 edge reads. Final elapsed 7.591199 ms. In the missing false-edge write case, 70 regions, two partitions, one read/two writes; actual 34 graph nodes/edges, 28 rounds, 68 node transfers/72 edge reads; precise non-unsupported CXN1003 for a.f69 at 77:10, no object, elapsed 6.678551 ms. The unknown polymorphic Strict class rejected at 1:1 CXN0001 (no graph, no validated LowIR, no object), elapsed 5.206810 ms. 

Initial, first corrected and final receipts are retained including the actual initial field projection IR and false rejection. The first corrected invocation's negative assertion used an extra diagnostic colon; the final test asserts the real exact format and all 12 cases passed. Independently audited WSL execution remains a separate receipt.

