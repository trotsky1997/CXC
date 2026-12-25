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

Observed actual-stage results: pending unique shared S10 compiler.

