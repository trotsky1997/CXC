# S40 CP44: selected actual direct/default construction traits

The actual matching CP43 original CX main crossed vendor is_object at
3433 and stopped at nlohmann/json.hpp:3805:35, undeclared
std::is_default_constructible<T>. Actual 5.344615338 s, rc1, no
object/link/target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp43-object-type.
Vendor adjacent 3824 genuinely delegates std::is_constructible<T,Args...>;
later conversion/emplacement constraints use it. Vendor uses its own
recursive pair/tuple default predicates; preserve them unchanged.

Existing CXC genuine __is_constructible intrinsic dispatches to
dev/src/sema/analyzer_traits.cpp trait_constructible: direct or value
initialization under unevaluated substitution, constructor/reference
binding, accessibility/deletion, destruction and abstract class checks.
Existing PA30 compile fixtures include dependent argument packs. Actual
selected type_traits lacks both class names. Add only is_constructible
derived from the genuine builtin and is_default_constructible derived
from its empty-pack case. No _v needed by the concrete vendor uses, no
vendor rewrite, fake predicate, new SDK component/header count/archive
or broad full traits claim. Standard relation [meta.unary.prop]:
https://eel.is/c++draft/meta.unary.prop .

There is a precise potential compiler gap in existing trait_constructible:
its array branch explicitly rejects nonempty arguments under an old C++11
comment. Current C++20+ parenthesized bounded-array initialization requires
actual semantics ([dcl.init]): https://eel.is/c++draft/dcl.init .
The direct fixture includes true bounded array initialization from one and
two values, too many rejected, aggregate paren cases and actual runtime
array/aggregate construction. If current actual compiler rejects these,
retain the precise diagnosis and scope the actual semantic fix with lane1;
do not invent a false trait, weaken tests or broaden a Strict waiver.

Actual unit has 60 static assertions: scalars/cv/void/function/reference,
bounded/unbounded array, default/explicit/argument/access/deletion/destructor/
abstract/nomove class cases, friend context, actual vendor-shaped recursive
pair/tuple defaults/constructibility, and true aggregate/array semantics.
Runtime expected target42 observes no trait side effects, exactly two
constructions and destructions, actual array/aggregate values. Real Native
compile/link physical proof, deliberate false assertion and same-source
Strict refusal, all genuine source identities; direct overlay only actual
selected wrapper and installed core/utility/tuple. Matching installed
positive only after actual wrapper and any required actual compiler
correction. No full Native JSON/Strict selfhost claim. Actual first direct refusal below; complete result remains pending.

## Actual first ordinary selected source refusal

Raw /evidence/S40/receipts/selected-constructible-source: actual final matching CP43 CXC
ordinary compile rc1 0.557975533 s, no object/link/target. Exact first
diagnostic:

ERROR: /opt/cx-m2-dev/stages/s40-native-self-bootstrap/cxc-source/dev/tests/fixtures/native_selected_constructible/main.cpp:32:1: static assertion failed

This is the real C++20 bounded-array direct-init trait positive at fixture
line32 (is_constructible<Arr,int,int>::value), matching the earlier observed
old-language array guard. No successful complete trait gate, no weakened
assertion or fake fallback. Actual compiler correction must be scoped to
real parenthesized bounded-array initialization semantics, with the same
fixture and genuine runtime array controls retained.

## CP44 targeted arithmetic array continuation (not yet executed)

Preserve all 60 original assertions and runtime array/aggregate controls.
Add five independent actual assertions on a known 3-element arithmetic
array: one supplied value, two supplied values including implicit double
to int conversion, all three supplied, excess rejected, and explicit class
conversion not admissible through element copy-initialization. Genuine
runtime controls check omitted elements are zero (two plus one across two
arrays), arithmetic conversion 19.75 to 19, and observable left-to-right
argument evaluation exactly 12 with each function called once. Original
case at line32 is retained. This is not class-array support or a broader
Strict admission; class noncopyability/destruction controls remain in
original fixture. The ordinary selected runner records these extra actual
runtime observations only after target42. Current total is 65 assertions.
Shared analyzer/lowering correction is lane1's actual bounded scalar-array
scope; the first rejected raw receipt above remains immutable. Standard
[dcl.init]/15.5 and [meta.unary.prop]/9 require the same genuine expression
semantics for trait and ordinary initialization, not a special true predicate.

## Actual post-array correction frontier

The independent real bounded scalar array gate completed 9/9. The extended
65-assertion selected source gate then actually compiled once on the corrected
candidate and refused at fixture main.cpp:37:1, static_assert of
is_constructible<Aggregate,int,double>::value. Its compile elapsed
0.432436211 s, rc1. Raw /evidence/S40/receipts/selected-constructible-source-array-init.
The former array assertions at lines32-34 and default aggregate line36
were crossed; no object, link, target or negative wrapper controls ran.
Do not infer completion of subsequent assertions or runtime from this result.

Actual initialize_class Parenthesized branch (analyzer_construction.cpp)
only reaches constructor selection; the existing parenthesized_aggregate
selector is used by class_prvalue, not direct local object init. Standard
[dcl.init]/15.6.2.2 at https://eel.is/c++draft/dcl.init requires the genuine
aggregate path only when no constructor is viable, with member-order
copy-initialization (narrowing permitted), default member initializers or
value-initialization of omitted members, and sequenced evaluation. It
differs from general brace elision and temporary reference lifetime rules.
The actual trait must follow genuine initialization and destruction semantics
([meta.unary.prop]/9). Proposed correction is a shared actual flat arithmetic
member record slice with matching ordinary local physical lowering, not a
trait-only predicate or general aggregate/Strict claim. Await root scope
approval and lane1 implementation; retain original 65 assertions and all
runtime checks unchanged.

## CP44 targeted flat arithmetic aggregate continuation (not yet executed)

Root approved the actual shared flat arithmetic aggregate initializer and
matching ordinary local lowering. Preserve all 65 previous assertions and
both actual rejection lines. Add three genuine trait assertions: permissive
arithmetic element copy-initialization, viable ordinary same-class copy and
move. Runtime checks one omitted double member value-initialized to zero,
left-to-right observable argument sequence12 (separately reset after arrays),
19.75 to int19 and int23 to double23, and ordinary same-class copied and moved
objects retain both values. These are actual ordinary storage and operation
controls, no synthetic trait truth or general aggregate/Strict claim. Source
now 68 assertions before any further confirmed default-member initializer
scope. The runner records these observations only after actual target42.

## Actual post-aggregate correction frontier

The independent actual flat arithmetic aggregate gate completed 10/10.
The extended 68-assertion selected wrapper gate compiled once on the corrected
aggregate candidate (installed-g1-cp44-declval-array-aggregate-runtime).
Actual rc1, 0.442583312 s. Raw
/evidence/S40/receipts/selected-constructible-source-aggregate-init. Diagnostic:

ERROR: /evidence/S40/receipts/selected-constructible-source-aggregate-init/overlay/type_traits:22:73: Native parenthesized aggregate requires 1 to 64 flat arithmetic fields

The note identifies only the wrapper's inclusion from fixture main.cpp:2.
No dependency/typed facts, object, link, target or wrapper negative controls
were emitted; exact template instantiation is not identified by raw output.
Actual note_user_provided marks explicit or user-provided constructors as
nonaggregates but returns early for defaulted/deleted declarations, and the
separate user_declared_constructor flag is recorded later. The current
IsAggregateClass helper uses the old not_aggregate flag. The first concrete
candidate in the fixture is line63 DeletedArg(int)=delete (empty class): its
scalar construction must be false by real constructor deletion, never treated
as an unsupported empty aggregate. C++20 aggregate classification excludes
user-declared or inherited constructors ([dcl.init.aggr]); root/lane1 are
checking the exact triggering instantiation before any correction. All 68
assertions remain intact; no broad fallback or false unsupported positive.

Root approved one separate actual diagnostic isolation of the exact original
DeletedArg declaration and false assertion, prepared at
/evidence/S40/cp44-deleted-arg-diagnostic-input.cpp. It uses the same actual
matching aggregate candidate, selected SDK and existing exact wrapper
source overlay as the failed complete gate, with diagnostic facts and a fresh
task-owned output path. No whole-wrapper replay and no test weakening. If the
isolated assertion fails with the same aggregate diagnostic, the exact cause
is confirmed; if it succeeds or differs, do not treat the hypothesis as proven.
No execution yet.

### Actual exact diagnostic isolation

One isolated actual matching Native compile of DeletedArg alone reproduced
the identical aggregate diagnostic at type_traits:22:73, rc1 0.386381461 s,
no object, link or target. Raw
/evidence/S40/receipts/selected-constructible-deleted-arg-diagnostic including
exact argv, source, stdout/stderr and candidate.diagnostic.json. Thus the
concrete original invalid constructor case is confirmed as a trigger, not
merely inferred from the ambiguous wrapper location. Genuine edition-aware
aggregate eligibility must exclude the user-declared deleted constructor
and preserve normal constructor resolution; no exception to the finite
aggregate bounds and no weakened assertion. Isolated diagnostic slot released.

## Actual complete selected source and matching installed gates

The dedicated actual constructor-classification gate completed 4/4. The
corrected final matching actual compiler then passed the complete selected
ordinary source gate 5/5, with all 68 assertions and original cases intact.
Raw /evidence/S40/receipts/selected-constructible-source-constructors.
Actual compile 0.415648095 s, ELF object 4720 B, 21 genuine dependency inputs
including 2232 B exact wrapper, actual typed ordinary Native accepted. Internal
cxclinker link 0.241982709 s, 2 actual objects and 56 relocations, validated
8192 B executable. Target42 0.005879086 s: zero trait side effects; two
real constructions/two destructions; actual arithmetic array/aggregate
values; three omitted array zeros, argument sequence12 and truncated19;
omitted aggregate double0, independent sequence12 and converted19,
actual ordinary copy/move values. Actual false semantic negative rc1
0.234849756 s and same-source Strict rejection rc1 0.711063925 s, no
negative objects. No generalized Strict acceptance.

Same matching installed-g1-cp44-declval-array-aggregate-constructors-runtime
selected actual wrapper passed installed-positive 3/3, without source overlay
or repeated negative actions. Raw /evidence/S40/receipts/selected-constructible-installed.
Actual compile 0.918335868 s, same physical 4720 B object/21 inputs and 2232 B
wrapper byte equality; actual link 0.282463896 s, 2 objects/56 relocations,
8192 B validated executable; target42 0.005841654 s, same actual observations.
No performance ratio claimed from distinct runs.

One actual original CX required main with matching final Native CXC,
actual original C++29 Strict manifest flags, advanced JSON line3805 to
nlohmann/json.hpp:3860:33 (std::add_lvalue_reference<T>::type undeclared
nested name). Actual compile 3.919013754 s rc1, one Native compile,
zero link, object absent, no target, no unexpected processes/connection
attempts. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp44-constructible.
This proves advancement of the original source frontier only; no full
Native JSON, accepted original CX object or self-bootstrap generation.
