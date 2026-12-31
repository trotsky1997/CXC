# S40 CP45: selected genuine lvalue-reference type transformation

Actual CP44 original CX main advanced from vendor is_default_constructible
line3805 to nlohmann/json.hpp3860:33 std::add_lvalue_reference<T>::type
undeclared nested name. Actual 3.919013754 s rc1, one compile, no original
object/link/target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp44-constructible.

The actual sole vendor use transforms T for is_range before its begin/end
detector. Existing CXC analyzer_traits.cpp transformed_type handles intrinsic
__add_lvalue_reference with referenceable check and actual TypeTable reference
collapse (type_table.cpp). Non-referenceable cv void and cv/ref-qualified
function types remain unchanged. Primary [meta.trans.ref]
https://eel.is/c++draft/meta.trans.ref and [dcl.ref]
https://eel.is/c++draft/dcl.ref require those exact properties. Add only real
selected class std::add_lvalue_reference with member type from that intrinsic.
No _t, rvalue wrapper, vendor edit, generic range addition, package/header
count or archive changes. Existing runtime reference-category roles unchanged.

Actual fixture checks 50 type assertions: scalar/cv, reference collapse,
cv void, incomplete object/union, enum, pointers/member pointers/nullptr,
bounded/unbounded/multidimensional arrays, plain/noexcept and qualified
functions; vendor-shaped dependent begin/end detection with actual selected
iterator, utility and initializer_list begin/end declarations plus ADL.
Lvalue-only ranges are detected through ordinary, lvalue and rvalue original
types, constant/rvalue-only/missing endpoints rejected. No generic std::begin
or std::end facade is added. A real runtime fixture observes same owner
binding, scalar mutation to23, actual two-element range endpoints and
function reference invocation; target42. Direct gate real Native
compile/link/target, deliberate false semantic refusal and actual same-source
Strict refusal; matching installed positive only later. Explicitly no generic
borrow/lifetime or Strict proof admission.

Isolated CP45 source/test/observer/doc prepared; no canonical changes or actual
execution before CP44 immutable capture/root release. If actual intrinsic or
dependent detector refuses, preserve exact first raw and coordinate a genuine
narrow correction rather than weakening fixture or adding a fake predicate.

## Actual direct selected source gate

Actual final CP44 CXC matching runtime passed the exact CP45 source wrapper
using the single actual source overlay; 5/5 actual actions. Raw
/evidence/S40/receipts/selected-add-lvalue-reference-source.
Compile 0.630188568 s rc0, 50 static assertions, actual ordinary Native typed
accepted, 3488 B ELF object, 22 genuine input identities and 2470 B wrapper.
Internal cxclinker link 0.270377279 s rc0, 2 objects, 9 relocations,
15 checked input sections, 25 checked input symbols, validated 8192 B image.
Target42 in 0.006270087 s: three same-owner reference bindings, actual
mutation to23, two-element range and callable reference returning23.
False assertion rc1 0.221031471 s, semantic error at false.cpp:3:1, no
object. Same-source Strict rc1 0.787633396 s with actual CXN0001 template
proof refusals in selected type_traits, no object. No general Strict,
allocator, range or borrow guarantee claimed. Matching installed positive
only after actual CP45 producer/install; no repeated direct actions.

## Actual matching installed positive and original CX frontier

Actual matching CP45 installed selected wrapper passed positive 3/3, no direct
negative repetitions. Raw /evidence/S40/receipts/selected-add-lvalue-reference-installed.
Compile 0.633008564 s, 3488 B ELF object, 22 actual inputs, 50 assertions,
2470 B actual installed wrapper byte-identical to selected source. Internal
link 0.225580384 s, validated 8192 B image, 2 objects/9 relocations. Target42
0.007149138 s, same 3 owner identities, mutation23, extent2, function23. No
performance comparison from separate runs.

One causal real original CX main with matching installed Native CXC advanced
from vendor line3860 to nlohmann/json.hpp:3929:16 undeclared nested-name
specifier. Actual compile 3.952156590 s rc1, one actual Native compile, no
object, link or target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp45-add-lvalue-reference.
This is actual header/semantic frontier progress only, not an accepted original
CX product or a Native Strict self-bootstrap generation. No repeat.
