# S08 CXCfronted: bounded C++23/26/29 edition semantics

Base: published milestone/0.1.0-m2-s07. Native-first, strict-safe-first,
efficiency-first. This stage closes the following concrete remaining
03A edition-specific language slices, not a claim of complete ISO C++23,
C++26 or draft C++29 support.

* C++23 P0849 scalar functional auto-copy, P2360 alias initialization in
  selection, P1938 consteval-if selected runtime arm with the real typed
  constant/evaluation proof and existing source/CFG coverage. Reuse actual
  parser and analyzer, no source-text pattern proof. Verify real older-edition
  rejection and current correct lexical/scalar semantics.
* C++26 P2573R2 typed reasoned deleted definition: literal survives AST,
  actual selected overload identity carries a deletion diagnostic, including
  substituted function templates; legal neighbor selection remains callable.
  Unevaluated reason is not executed. Reject invalid encoding/numeric escape,
  non-string and earlier-mode cases without artifacts. Escape diagnostic
  controls to preserve a single diagnostic record. Only a genuine inert
  deleted declaration may satisfy current scoped Strict; a selected deleted
  function is ill-formed. Macro uplift and general type/ABI closure are not
  claimed.
* C++29 experimental P3568R4 lexical named break/continue: actual semantic
  target selection, nearest matching name, multiple labels and ambiguous goto
  rules. Actual lexical target work and rejection counts; known loops are
  still outside bounded current Strict runtime policy, with general LowIR
  control-flow proof uniquely assigned to S09. No advertised C++29 standard
  feature completeness.
* Existing C++23 terminal labels, explicit-object/static operators, implicit
  move and multidimensional indexing are ordinary typed language slices
  only where applicable; object layout, class lifetime/ABI, general loop CFG,
  modules, stdlib, reflection and unimplemented standard proposals remain
  their recorded later scope or explicitly unsupported. No duplicate runtime
  acceptance from historical evidence.

Direct typed unit + distinct public AST/semantic/Strict transactions and
actual ELF/internal link/run precede acceptance; independent measured work
and rejection/resource instrumentation is part of S08. Preserve earlier
source/runtime identity and all proof obligations. Report actual
native-language-edition-scope-v1, numeric cxxEdition and
editionFeatureChecks, not fabricated standard capability macros.

Official WG21 references:
- P0849R8 https://wg21.link/p0849r8
- P2360R0 https://wg21.link/p2360r0
- P1938R3 https://wg21.link/p1938r3
- P2573R2 https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p2573r2.html
- P3568R4 experimental https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3568r4.html

Initial actual C++26 reason was wrongly rejected: C++ parse tokens retain
the concatenated literal spelling, whereas only C parse tokens keep a decoded
StringLiteralValue pointer. Preserve the phase-7 tokenizer's actual compact
prefixed/numeric string flags; decode the actual validated ordinary string
once when assigning the selected semantic entity's reason. No redundant copy
of every C++ string or textual imitation of source tokens. The positive fixture
and malformed controls remain unchanged.

The independent measured workload (same active lexical chain at depth 64)
actually visited 130,048 label candidates for 1,024 accepted named jumps
(127 inspections per request, elapsed 35.912347 ms). This demonstrates
deterministically repeated lookup, not a nominal timing benchmark. Cache the
last successful actual selected label+target only for the current lexical
chain; invalidate both push and pop, and recheck jump suitability even on a
hit. No failed/unknown lookup is memoized. Independent real same-input work
counters, equal selected results, shadowing, unsuitable target and failed
publication gates will establish the improvement.

## Actual receipts

Initial necessary dependency action had an operational retarget omission:
the traversal incorrectly treated the .d directory as a file, so the first
link used stale parser call signatures and failed (14 C++ unit actions,
22,319.348 ms). Retargeted 685 actual dependency files, skipping directories;
the real resumed closure launched 134 C++ unit actions before the cloud
executor disconnected, without a completion receipt. With prior objects
intact, the exact reconnect continuation linked after 64 further C++ unit
actions in 65,684.412 ms. Preserve the original failure and interrupted
logs; do not infer a total completed count/elapsed for the interrupted run.
The actual reason correction and measured lookup memo built 184 affected
C++ units in 173,483.717 ms and linked the shared Native compiler.

Final public reason fixture: C++26 and experimental C++29 real AST reason,
Native Strict selected good overload, actual ELF/internal-link/run exit42.
Seven independent negatives (also attempted actual compile-side output)
all failed without a new object or replaced preexisting semantic artifact.
Old C++23 rejected at 2:34; selected deleted overload at 3:21, actual
deleted function template specialization at 2:19, encoded, numeric and
non-literal message at 1:15; control newline reason printed escaped rather
than a forged diagnostic line. Direct typed graph unit confirmed actual
live selected entity distinct from deleted entity, literal reason retained
and exact declaration1/selected-deleted-use0 (5,772.664 ms build+run).
Direct report unit verified numeric mode, actual feature counter and
unchanged exact source/runtime CFG coverage.

Final strict direct typed unit 111/111 and actual public CLI 118/118:
45 safe Native compilation/internal linkage/execution, 53 actual Strict
rejections and 20 real frontend rejections, with no unsafe case executed.
Unit/link elapsed 6.787 s; actual CLI 3.038 s. C++23/26/29 actual auto-copy
per mode and alias/consteval runtime branch proof; current edition gates
preserve actual previous proof obligations. This is not a full Strict or
full C++ edition claim.

Independent final 17/17 actual trace. The identical 1,024 requests at
depth64 now have 1,023 real cache hits, one miss and 127 candidate
inspections: 130,048 -> 127, 99.9023% fewer actual inspections.
Original elapsed 35.912347 ms / analyze 3.95192 ms; first post-fix
35.296625 / 3.4129 ms, final 32.465189 / 2.92976 ms, all observations
on the same source, not a universal speed claim or timing guarantee.
Exact actual selected target values and cached-switch break then unsuitable
continue rejection, push/pop shadow and absent/non-enclosing invalid
transfers passed. The initial post-fix switch test had a case label that
ended its active lexical scope before the second jump; corrected the
fixture to use one actual compound scope and verified one real hit and a
real rejection, with the initial test receipt retained. No change of
product behavior, no false hit claim, no general loop CFG admission.


