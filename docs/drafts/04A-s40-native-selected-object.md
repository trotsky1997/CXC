# S40 CP43: selected actual object type trait

The actual matching CP42 original CX main crossed nlohmann/json.hpp:327
convertibility and stopped at 3433:45 std::is_object<T>::value, undeclared
nested name. Actual 3.897036523 s, rc1, no object/link/target. Raw
/evidence/S40/receipts/cx-entry-selected-g1-cp42-convertible.

The sole current vendor use gates its genuine iterator_traits<T*, ...>
partial specialization: the object pointee can form a reference T&, while
void/function pointees must not instantiate that specialization. The current
selected type_traits lacks is_object. Existing genuine CXC __is_object
builtin (gnu_builtins and analyzer_traits.cpp IsObject) implements the
object category as not function, not reference, not cv void. It does not
require completion or layout. This corresponds to the actual object
category ([basic.types], [meta.unary.cat]):
https://eel.is/c++draft/basic.types
https://eel.is/c++draft/meta.unary.cat

Add only actual selected std::is_object<T> deriving bool_constant from the
compiler builtin; no _v alias required by the current concrete use, no
vendor edit, arbitrary false predicate, new SDK path/count/archive or broad
trait claim. Direct actual fixture 50 meaningful static assertions:
cv scalars/nullptr, incomplete class/union, enum, array bounded/unbounded,
object/function/member pointers, references, cv void and qualified/noexcept
functions; exact actual vendor-shaped dependent pointer iterator traits
and SFINAE including incomplete and array pointees, function/void rejection.
Actual target reads the valid object pointer and confirms rejected categories
select the non-object overload rather than form invalid references. Actual
ordinary compile/link/target, deliberate false assertion and same-source
Strict refusal; no blanket generic class/trait admission. Direct header
overlay is only the genuine selected wrapper, existing real installed
core/iterator dependencies; matching installed positive only after coherent
header refresh. If genuine builtin mismatch, preserve exact diagnostics and
correct actual semantics rather than change the answer. Actual direct results below, matching installed result below; no full Native JSON or self-bootstrap generation.

## Actual ordinary Native selected source gate

Raw /evidence/S40/receipts/selected-object-source, all five actual actions matched expected
outcomes. Compile 0.754469603 s, 2096B physical object,
19 physical input identities, 1908B selected wrapper, 50 static
assertions; actual selected core/iterator dependency identities. Native
internal link 0.313153051 s, 2 objects/10 relocations/
8192B image. Actual target42 0.010797894 s with real object
pointer read42 and two rejected non-object pointer-category overloads.
False assertion rc1 0.236111774 s; same-source Strict rc1
0.757873966 s, both no object. Exact first diagnostic lines:
- false-refusal: ERROR: /opt/cx-m2-dev/stages/s40-native-self-bootstrap/cxc-source/dev/tests/fixtures/native_selected_object/false.cpp:3:1: static assertion failed
- strict-refusal: ERROR: /opt/cx-m2-dev/stages/s40-native-self-bootstrap/installed-g1-cp42-trivial-copy-convertible-leaf-runtime/sysroot/usr/lib/cxc/freestanding-headers/include/cx/type_traits_core.hpp:22:1 [CXN0001] template declaration outside native basic concrete function proof

No generic trait/class Strict admission or JSON completeness claim; matching
installed positive below and physical header count unchanged.

## Matching actual installed positive

Raw /evidence/S40/receipts/selected-object-installed: actual selected coherent CP43 SDK, no
overlay, source/installed wrapper exact byte equality verified (1908B),
actual core/iterator input identity. Compile 1.088397517 s,
2096B object/19 input identities, 50 static assertions; actual
internal link 0.320299990 s, 2 objects/10 relocations/
8192B image. Actual target42 0.011639143 s, one valid object
pointer read and two non-object pointer fallbacks. Direct false/Strict
controls not repeated. No complete Native JSON or full trait admission.

## Actual original CX main frontier

One actual matching coherent CP43 original CX main compile crossed prior
vendor nlohmann/json.hpp:3433 is_object and stopped at 3805:35
std::is_default_constructible<T>, undeclared. Actual 5.344615338 s, rc1,
no object/link/target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp43-object-type.
No full Native JSON product or self-bootstrap generation claim.
