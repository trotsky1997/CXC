# S40 CP42: selected actual implicit conversion trait

The actual CP41 original CX main moved beyond the earlier ranges include
blocker and stopped at vendor nlohmann/json.hpp:327:5 undeclared name. The
expression is exactly std::is_convertible<detected_t<Op, Args...>, To>
in the genuine detector alias. Actual 4.008228025 s, rc1, no
object/link/target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp41-pattern-cli-declaration.

The existing selected type_traits header lacks is_convertible, but CXC
already has genuine __is_convertible builtin: dev/src/lex/gnu_builtins and
dev/src/sema/analyzer_traits.cpp IsConvertible/IsConvertibleTo through
trait_convertible. It performs actual unevaluated implicit/copy-initialized
conversion, void and array/function distinctions, selected constructor and
destruction eligibility. Existing PA30 source contains dependent/explicit/
array/function conversion fixtures. This does not establish current selected
wrapper proof by itself.

Add exactly the real selected std::is_convertible<From,To> trait deriving
from bool_constant<__is_convertible(From,To)>, the class shape demanded by
current vendor. No _v alias needed by current concrete vendor use, no
vendor detector rewrite, hosted workaround or generic new traits. Trait
preconditions are those of [meta.rel] (complete types, cv void or
array of unknown bound): https://eel.is/c++draft/meta.rel . This is
Comptime type information, not an unchecked runtime cast or lifetime proof.
If actual CXC intrinsic mismatches a real conversion case, keep that actual
refusal and correct only genuine compiler semantics, not a narrow false
trait answer.

Actual Native source fixture has 42 static assertions: arithmetic,
reference/cv qualification, pointer adjustment and decay, void, array and
function, implicit/explicit/private/deleted conversion and constructor,
private/ambiguous inheritance, deleted/private destructor, abstract and
nonmove return, actual vendor-shaped dependent detected_t with nonesuch
failure. Runtime target verifies no trait-evaluation side effects and one
actual valid conversion. Direct selected source overlay is only the actual
changed type_traits header and real installed core closure; exact dependencies
and physical object/link, one deliberately false assertion refusal and
same-source Strict refusal. No blanket Strict generic trait/class admission.
Only matching installed positive later; header count/archives unchanged.
No host reference unless genuinely necessary, no full compiler rebuild
solely for this source header. Actual direct results below, matching selected installation result below; no full Native
JSON or self-bootstrap claim.

## Actual ordinary Native selected source gate

Raw /evidence/S40/receipts/selected-convertible-source, all five actual actions matched expected
outcomes. Actual compile 0.347876100 s, 1688B ELF object,
12 physical input identities, 42 static assertions, actual source wrapper
1692B and actual installed core identity, no new package. Internal link
0.249471694 s, 2 objects/11 relocations/8192B physical image.
Actual target42 0.006945100 s with zero evaluation side effects and one
actual runtime implicit conversion. False assertion actual rc1
0.217094539 s and same-source Strict actual rc1
0.514123639 s; both no object. Exact first diagnostic lines:
- false-refusal: ERROR: /opt/cx-m2-dev/stages/s40-native-self-bootstrap/cxc-source/dev/tests/fixtures/native_selected_convertible/false.cpp:3:1: static assertion failed
- strict-refusal: ERROR: /opt/cx-m2-dev/stages/s40-native-self-bootstrap/installed-g1-cp41-remove-pointer-register-runtime/sysroot/usr/lib/cxc/freestanding-headers/include/cx/type_traits_core.hpp:24:1 [CXN0001] template declaration outside native basic concrete function proof

No broad Strict trait/class admission or JSON completeness claim. Actual
matching installed positive below; current header count unchanged.

## Matching selected installed actual positive

Raw /evidence/S40/receipts/selected-convertible-installed, selected coherent CP42 runtime,
no overlay. Runner checked exact installed/source wrapper material equality,
actual 1692B header and core dependency. Compile 0.425045114 s,
1688B physical object/13 input identities, 42 static assertions.
Actual internal link 0.246431038 s/2 objects/11 relocations/
8192B physical image. Target42 0.006352987 s, zero evaluation
side effects and exactly one actual runtime conversion. Prior direct false
and Strict controls not repeated; no broader trait/JSON claim.

## Actual original CX main frontier

One actual canonical original CX main compile on matching CP42 selected CXC
crossed the prior vendor nlohmann/json.hpp:327 detector alias and stopped at
json.hpp:3433:45 std::is_object<T>::value, undeclared nested name. Actual
3.897036523 s, rc1, no object/link/target. Raw
/evidence/S40/receipts/cx-entry-selected-g1-cp42-convertible. No full Native
JSON or self-bootstrap generation claim.
