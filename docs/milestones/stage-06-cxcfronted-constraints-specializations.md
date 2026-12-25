# S06: Native concepts, constraints and specialization selection

The CXCfronted primary template, associated predicate and canonical
arguments remain the source of truth for selection. For a concrete
function instance the actual `predicate_result` on the existing
specialization viability path records its associated predicate plus
the real satisfied state; a dependent result is not a proof. This
does not perform a second constraint evaluation in Strict. Explicitly
defined function specializations retain their own real selected body
and primary identity, not the generic template body.

Actual semantic telemetry exposes predicate key requests/hits/evaluations,
dependent results and visited atomic checks; normalized predicate/concept
requests/hits/builds and canonical atom lookups; ordered-pair subsumption
requests/hits/evaluations/visited work; and partial candidate matches,
selections and cached ordering requests. A repeated successful predicate
uses its real cached evaluation.

Subsumption's streaming fallback can otherwise explore exponentially
many clauses when the bitwise shared-atom path is not applicable. The
actual traversal (DAG/stream/bitwise steps) has a per-pair 2^22 work
budget. An exhausted traversal reports `constraint subsumption work
limit exceeded` at its predicate source and never caches a guessed
ordering or publishes a partial semantic artifact. Partial-specialization
ambiguity reports the actual canonical template-id request location rather
than unrelated first source byte. Existing recursion depth protection is
preserved.

The current Native Strict scope `native-constraint-scope-v1` adds actual
`constraintSelectionChecks` and `specializationChecks` plus observed
`normalizedConstraintSelectionChecks`; the previous scoped proofs and
`fullStrict:false` remain. Class partial/explicit specialization tests
are typed identity/member type selection only, not runtime class layout
or broad class ABI/Strict. Arbitrary constexpr remains S07.

Language anchors: [temp.constr.normal](https://eel.is/c++draft/temp.constr.normal),
[temp.constr.order](https://eel.is/c++draft/temp.constr.order),
[temp.spec.partial.match](https://eel.is/c++draft/temp.spec.partial.match).

Actual gates: direct semantic entity and selected predicate identity,
real semantic transaction positive/ambiguous, actual independent
constraint-cache/normalization and bounded resource trace, selected
existing PA related inputs, complete inherited and new Strict scoped
real ELF/link/run/rejection, and separate pure CX joint actual path.
Build monotonic elapsed and compiler phase clocks recorded without
inventing a speedup baseline.

## Actual results

- One shared source build and link passed, 189 affected CXX translation
  units in 163,189.712 ms monotonic elapsed; unchanged source objects
  reused. This is an actual build duration, not a comparative speedup.
- Selected unchanged original PA cases passed PA14 3/3, PA15 3/3,
  PA17 2/2, PA18 1/1, PA19 2/2: total 11/11 actual runner and reference
  comparison, 650 ms. No claim of full later assignment acceptance.
- The actual direct typed selection unit passed: chosen concrete
  associated predicates are satisfied, actual normalized identities
  and distinct chosen function primary entities observed; deduced and
  explicit argument spellings reuse the same selected entity. Actual
  explicit function specialization has its own body, and primary,
  pointer/const-pointer partials and explicit class specialization
  expose their distinct member alias types. Eight predicate evaluations,
  four hits, four normalization builds, two subsumption evaluations,
  six partial candidates and two selected partials.
- Real public semantic transaction passed. Positive 8.966 ms elapsed,
  parse/analyze/print 1.660/2.155/0.367 ms. Actual late partial
  ambiguity at bad.cpp:4:16 (6.180 ms), preserving prior output;
  standalone failure 4.474 ms with no publication. Real ambiguity
  considered two partial candidates/two matches, no chosen partial.
- Independent DAG workload: 2,048 selected calls, 4,198 predicate
  requests/4,142 hits/56 evaluations, 106 atomic checks; normalization
  55 requests/27 hits/28 builds; two actual interned atoms; subsumption
  4,096 requests/4,094 hits/two evaluations/six visited steps. Elapsed
  45.234 ms with parse/analyze/print 24.063/8.724/4.078 ms.
- Independent partial selection workload: 2,048 type aliases,
  2,049 requests/2,045 hits/four class entities and three demanded
  bodies; six candidates/three matches/two selections, four order
  requests/two hits/two evaluations; elapsed 36.314 ms, actual phase
  clocks 27.375/3.053/0.682 ms. No duplicated predicate evaluations or
  body requests were observed that justify another speculative change.
- Real 21-pair reverse-order subsumption work reached precisely
  4,194,304 charged steps, diagnosed source budget.cpp:45:9 in
  558.437 ms, no emitted dump or completed selected body. False
  and missing requirements, unrelated-atom ambiguity at 6:10 and
  partial ambiguity at 4:11 likewise failed without output.
- Actual Native Strict 84/84 direct typed unit (5.500 s) and 84/84
  public CLI (2.159 s), 31 real ELF/internal-link/run accepted,
  53 true compile-only rejects. Actual constrained-type 2 selected
  checks/0 normalized/0 specializations, head and trailing each
  1/0/0, composed overload 1/1/0, explicit 0/0/1 and constrained
  explicit specialization 1/0/1. Concrete instance and explicit
  specialization uninitialized return CXN1003 at 5:12; escape
  CX2004 at 5:12; unsupported pointer argument 6:12, no admitted
  instance. Frontend unsatisfied at 4:21 and ambiguity at 6:21.
  The report serialization unit passed. Joint pure CX and additional
  process audit evidence belong to the separate actual joint owner.
