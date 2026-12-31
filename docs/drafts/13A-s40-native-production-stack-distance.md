# S40: actual production stack-distance unsigned LP64 value proof

This is a narrow real language prerequisite for the current full compiler
self-bootstrap frontier, not a self-build. stack_bytes_used is used by
the real CXC ABI encoder, ABI fact reader, semantic analyzer/constant
interpreter, parser and lowering recursion limit. The pure function's
existing body and C++ signature are preserved in a small
support/stack_distance.h using actual <cstdint>; the actual production
support/stack_budget.h includes it, no duplicate implementation. Inputs
are already converted numeric addresses; no pointer access/conversion,
stack object lifetime, allocation or general pointer proof is claimed.

The prior exact actual producer was asked once to compile the newly
shared production header and authored boundary witness, without execution:
rc1 in 35.852433 ms, actual original stack_distance.h:8:1 CXN0001
function result/arity and both parameters outside native scalar scope,
10:9 actual return/value type refusal. No object or target. Existing
strict source only admitted bool and int/unsigned int. This exact
unsigned ABI-sized operation is required by real current production.

New scope admits direct same-TU runtime Linux LP64 unsigned long
(including actual std::uintptr_t) value, initialization, pass/return,
typed same-width comparisons/subtraction only. No narrowing, signed
64-bit, pointer transformation, division, shift or general arithmetic,
new reference loans, arrays/classes, template or constexpr/group proof.
Actual typed compare/subtract identities are retained through lowering
and independently checked against actual signless I64 LowIR, with
unsigned relational predicates or exact modulo subtraction; no
nowrap assertion, no using a signed int64 interval for a uint64
range. A missing/unselected physical operation never counts as a proof.
The existing scalar initialization CFG, ABI/MIR width and native machine
and ELF proof remain required. Report distinguishes typed comparison/
subtraction counts and actual matched LowIR checks. Existing 32-bit
range analysis is not weakened.

The direct production proof unit tests real LowIR selected I64
operations, exact unsigned comparison and modulo subtraction, wrong
signed predicate/operation/nowrap/missing selection. Actual CLI will
compile the production header, exercise both branches and true
UINT64_MAX boundary values, internally link and run actual target42,
plus six precise controls rejecting unproved width operations/conversions
without publishing objects. Full CXC and CX self-bootstrap remain
blocked on actual complete source and runtime closure.

Actual shared new candidate build/tests to follow.

## Actual corrected current candidate

One shared normal maintenance increment compiled 140 C++ units and linked
successfully in 80.554864363 s. The broad genuine dependency rebuild
follows the actual stack_budget production header and shared compiler
headers; this is not Native self-bootstrap. Current compiler38,835,936 B.
Fresh actual core SDK install193.774771 ms. Actual focused CLI9/9 first
pass85.703206 ms: the same previously refused actual shared helper
compiled in 9.234758 ms, actual internal link4.944969 ms, real native
target42 in 0.282112 ms; all six unsupported add/division/shift/signed
width/narrowing/pointer transformations refused without an object.
Actual typed comparisons6/subtractions2, actual matched LowIR6/2,
integer proof 8/8 checks, work180/state54. Actual CFG46 nodes/60 visits,
2 machine functions/55 instructions/196 code bytes, two ABI functions/
5 calls/12 parameter checks/14 return checks, physical object3136 B.
Direct actual production rule unit8/8 compile/link1.318801535 s and run
3.099542 ms. No additional compiler correction or build was needed.
The successful function is one actual reused production prerequisite,
not a full source closure or any inference of pointer lifetime.
