# S05: Native template entities and lazy instantiation

Only basic template parameters, direct call deduction, canonical instance
identity and actual instantiated definitions are in the S05 stage scope.
The existing CXCfronted semantic graph uses a template entity plus its
canonical argument list as the instance key. A repeat uses that entity;
the demanded concrete function body is cloned and analyzed, not accepted
because its generic source appears safe. Class templates in the typed
tests establish type identity and dependent member-type substitution;
no class ABI/layout or runtime Strict claim is made.

Actual `cxc emit semantics --backend=native --stats` now records separately
the canonical function-template and class-template key requests, returned
existing identities (`*_hits`), inserted entities (`*_entities`), actual
function/class definition requests, completed-definition reuse, in-progress
requests, completed instantiated function/class counts and maximum actual
instantiation-entry depth. Requests start when arguments have matched the
head and the canonical key is available; failed matching is not falsely
called a successful lookup. A successful ordinary metaprogram-free direct
call has its instance recorded once and each repeat reaches that key.
Definition counts and key hits are not the same as Strict admission.

The new policy scope `native-template-scope-v1` retains all S01–04
initialization, borrow, conversion and lookup proofs. It records actual
distinct checked template instances, selected template-call checks, and observed reuses of already admitted instances;
unsupported/dependent/recursive/unknown runtime proof paths fail closed.
It continues to report `fullStrict:false`. Concepts, constraints,
specialization selection, constexpr and full class ABI are later stages.

Language anchors: [temp.inst](https://eel.is/c++draft/temp.inst),
[temp.deduct.call](https://eel.is/c++draft/temp.deduct.call),
[temp.type](https://eel.is/c++draft/temp.type).
Actual gate commands are the direct semantic identity unit, public
transactional template facts, independent reuse/instantiation trace,
selected unchanged PA14/PA15/PA17/PA18 inputs in this scope, and actual
Native Strict scalar instance compilation/ELF/internal link/execute plus
negative rejection. Preserve existing phase clocks and measure actual
elapsed for this necessary build and invocations; an elapsed observation
without a comparable prior measurement is not a speedup claim.

## Actual results

- The shared candidate built and linked once, with 168 actual affected
  C++ translation units and 162,963.892 ms monotonic elapsed (GNU C++23
  build producer, no Hosted frontend in the actual Native user path).
  Unchanged dependency objects were reused. This is a measured absolute
  build duration, not a comparative speedup.
- The selected unchanged original reference fixtures passed PA14 8/8,
  PA15 3/3, PA17 1/1 and PA18 2/2 (14/14 total, 589 ms actual process
  elapsed including the original runner/comparator). No claim is made
  that the later complete assignments have been accepted.
- Direct semantic graph test passed: five function template requests,
  two hits, three distinct entities and three actual completed bodies;
  three class template requests, one hit, two distinct entities and two
  demanded definitions, depth 1. Default argument and alias identity
  share the same class pointer. Deduced and explicitly aliased arguments
  share the same concrete function pointer; distinct bool instantiation
  has a distinct entity; cloned body actually binds its own parameter.
  Literal integral non-type argument identity is also directly observed.
- The public semantic transaction test passed. Its valid invocation
  took 5.235 ms elapsed; parse/analyze/print were 1.187/0.815/0.059 ms.
  A later invalid explicit arity actually failed at bad.cpp:2:18
  (no viable function); previous output remained intact and no new
  output appeared on the standalone failure. Observed elapsed 4.741 ms
  for the late failure and 3.097 ms for the standalone failure.
- Independent large workload actually selected 12,288 concrete calls:
  12,288 function key requests, 12,285 hits, three entities and exactly
  three demanded definition dispatches. 3,073 class key requests,
  3,069 hits, four entities, three class bodies; the undemanded entity
  did not instantiate its body. Zero in-progress or repeated body
  dispatches. Elapsed 300.402 ms; parse/analyze/print 227.260/38.014/
  25.733 ms. No redundant template-key requests or body instantiation
  were observed in this workload. The larger parse clock does not itself
  establish a template optimization opportunity.
- The recursive compile-time-only demand reached attempted depth 2,049
  with 2,048 completed bodies and cleanly rejected at depth.cpp:1:30,
  no artifact, elapsed 17.152 ms. Deduction mismatch and bad arity also
  rejected at 3:10 with no entities or published output.
- Actual Native Strict 72/72 direct typed unit (5.241 s for its actual
  invocation/build-and-test wrapper) and 72/72 public CLI (1.811 s);
  25 accepted real ELF/internal-link/run and 47 rejected without object.
  Repeated specialization calls observe 1 instance/3 calls/2 reuses;
  two distinct and transitive instances each observe 2 instances/2 calls.
  Readonly instance borrows retain the prior closedAliasReads proof.
  A concrete uninitialized return rejected CXN1003 4:12, local escape
  CX2004 4:12, unproved arithmetic and recursion at 3:12, unsupported
  pointer argument at 5:12 with no admitted instance; frontend bad
  explicit and deduced arguments rejected at 3:21. No rejected input
  was executed. Report serialization gate passed. Joint pure CX actual
  user project and process audit are recorded by their separate owner.
