# Hosted Strict C++ editor fact producer: outstanding dependency and implementation handoff

Status: source investigation and prospective acceptance fixture; no new compiler
product, new hosted fact producer or passing hosted editor-fact execution is
claimed. Frozen v17 actual CXLSP/CXTSP raw native dual-client cases passed 3/3.
The two complete SDK Cpp2 tests failed before RPC.

## Observed failure, precise ownership

The actual v17 CX check with the complete SDK inner CXC driver succeeded at
ordinary project syntax checking and actually invoked the SDK cppfront. Its
compile-material file contains the generated physical C++ source, original
Cpp2 source, and actual map artifact. Semantic collection separately returned
unsupported with compiler exit 2:

    cxc: the strict C++ subset needs the CXC hosted C++ frontend

This occurred in both original complete-SDK fixtures
`cxlsp_cxc_aggregate_cpp2_maps_cli.py` and
`cxlsp_cxc_mapped_type_conflict_cli.py`. The first run evidence is retained,
including the genuine native request argument list and actual compiler result.
No header omission, alternate compiler, changed safety flag or fabricated
report was used. Cppfront discovery is no longer the first blocker when the real
inner driver is explicitly selected. The new launcher-aware discovery change
is independently scoped.

## Current primary source contracts

* [CX Analyzer invocation](https://github.com/trotsky1997/CX/blob/milestone/0.1.0-m1/src/analyzer_compiler.cpp)
  preserves the existing compile safety flags but currently selects
  `--backend=native --compile-device=cpu --emit-editor-facts`. Successful
  JSON `cxc.editor-facts.v1` is required; failed output is not collected.
* [CXC driver](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/dev/cxc.cpp)
  treats native primary emit views as native-only, and separately requires
  the hosted GCC C++ frontend for the existing Strict/Verified modes.
  Its reported safetyFrontend is null for native. Therefore neither
  explicit native + Strict nor explicit hosted + old native emit is a
  supported editor fact route. Leaving out Strict would silently change
  the selected compilation context and is not a resolution.
* [Hosted SDK profile](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/sdk/PROFILE.md)
  separates hosted language/library/Strict support from native compiler
  views. [Strict manual](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/manual/safety.mdx)
  documents ordinary hosted Strict syntax-only use.
* Hosted [diagnostic facts patch](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/sdk/patches/11-gcc17-diagnostic-facts.patch),
  [overload query patch](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/sdk/patches/13-gcc17-overload-query.patch),
  and [safety patch](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/sdk/patches/08-gcc17-safety.patch)
  provide distinct typed diagnostic, overload and safety reports. Their
  accepted-event hooks are not a complete editor declaration/type producer.
* [Native editor range contract](https://github.com/trotsky1997/CXC/blob/milestone/0.1.0-m1/dev/docs/editor-identifier-ranges.md)
  only emits physical identifier byte ranges when genuine producer spelling
  provenance is available. This must remain the range boundary for any
  future hosted provider as well.

## Supported future route, dependency ordered

There is no supported genuine hosted Strict full editor-facts route in the
current source or observed SDK. The immediate prerequisite is a new real hosted
semantic producer in the pinned GCC C++ frontend, not a CX adapter which renames
diagnostics or overload events into the native editor schema.

1. **CXC hosted producer source and fixtures.** Define a separate explicit,
   versioned hosted editor-facts capability and report contract. Observe
   actual successful declaration/typed expression nodes in the hosted
   frontend, before their owning semantic tree/locations become unavailable.
   Begin with a small ordinary written declaration and use, and a known
   context type only where the frontend itself recorded it. Each type/entity
   identity belongs to that compilation report; native frontend IDs and
   hosted IDs do not share a namespace. Record exact physical identifier
   byte ranges only for genuine owned locations; omit unsupported/generated,
   ambiguous or unavailable locations. Do not infer complete argument,
   ownership, module export or reference identity from a spelling.
2. **Driver and packaging.** Implement an explicitly supported hosted
   editor sidecar/emit selector alongside, not in place of, the existing
   native primary emit. Exactly one translation unit; bounded result;
   no compilation/link/run side effects beyond the explicit syntax check and
   requested report; failed or incomplete reports are not successful facts.
   Keep the actual selected CXC SDK frontend, Strict/Verified options,
   include/defines/sysroot and normal existing policy. Gate availability
   through the packaged matching frontend capability convention, with a real
   actual hosted producer test; source inclusion or existing diagnostic
   capability must not advertise hosted editor facts. CPU is the only hosted
   compile stage presently advertised; an explicit unsupported device
   request stays unsupported.
3. **CX analyzer consumer.** Only after that capability and real report
   exist, use the supported hosted sidecar for an explicitly hosted Strict
   compilation. Preserve source/working directory/compile context and
   profile, exact current material binding and existing failure/size guards.
   Distinguish hosted producer/engine identity from existing native fact
   origin; do not label hosted observations as native CXC observations. A
   missing capability, report failure or stale bytes remains unavailable.
   Existing native legacy editor-fact route and report semantics do not
   change. No silent fallback to a different safety policy.
4. **Acceptance and packaging.** Actual supported ordinary hosted Strict
   declaration/use, real report-owned type/identifier range and explicit
   coverage controls, with independent unit/instrumentation assertions.
   Actual strict negative syntax case must still fail with no successful
   semantic acceptance, and an old SDK must remain unsupported. Rebuild
   the packaged SDK with the real producer and its normal inventory.
   Then actual full SDK CX Cpp2 check using mandatory Strict and complete
   support headers, verify genuine generated source/map and semantic
   provenance, actual CXLSP/CXTSP reverse mapping/type queries, changed
   input/stale/conflicting context and current rebind. The two frozen
   public fixtures remain open until that complete route runs successfully.
   A Cpp2 translator-only pass, hosted syntax-only check, safety diagnostics,
   fake normalized provider or raw native report under another profile does
   not satisfy this acceptance.

## Source-only boundary fixture

`dev/tests/hosted_strict_editor_boundary_cli.py --compiler COMPLETE_CXC_DRIVER
--directory FRESH_FIXTURE_ROOT` checks the presently supported hosted Strict
plan and ordinary syntax-only compilation, and the explicit unsupported
native+Strict / hosted+old-native-editor-view requests. It records actual
process output separately and does not execute the source, request weakened
safety or synthesize a report. This is a boundary regression for current
compiler versions, not the future positive hosted producer test. Source-ready
only: no new execution, build, or acceptance is claimed for this fixture.

Original roadmap scope 03A/33A and CX 19.3/19.5 remain pending for the new
hosted producer/consumer path. Do not mark either full SDK acceptance row.
