# S40 CP46: selected genuine assignment traits

Actual original CX main crossed selected add_lvalue_reference and stopped at
nlohmann/json.hpp3929:16 std::is_move_assignable<T>::value undeclared;
3.952156590 s rc1 one actual compile, no original object/link/target.
Raw /evidence/S40/receipts/cx-entry-selected-g1-cp45-add-lvalue-reference.
Adjacent3930 and4011/4012 genuinely use copy/move assignment disjunction in
object/array construction. Later4917/5071/5095 genuinely std::is_assignable.

Existing Analyzer::trait_assignable (analyzer_traits.cpp) constructs actual
typed unevaluated assignment with real overload selection, access/deletion,
reference category and conversion checks under SoftSubstitution. Existing
__add_lvalue_reference/__add_rvalue_reference reflect actual compiler type
table reference collapse and preserve non-referenceable type. Use exact
existing __is_assignable(T,U), plus move/copy predicates from those internal
transforms and const T. Primary [meta.unary.prop]
https://eel.is/c++draft/meta.unary.prop. No extra public add_rvalue/_v/aliases,
vendor changes, header count or package changes. No arbitrary class/layout
or Strict admission: if real compiler semantics mismatch, preserve first
diagnosis and scope actual correction rather than invent false trait results.

Actual fixture checks scalar/cv/reference/void/function/array/member/pointer
categories, reference collapse and deleted/private/copy-only/move-only,
ref-qualified, const assignment and normal conversion selection, selected
real string/vector assignment paths and vendor-shaped object/array conversion
predicates. Runtime zero trait side effects, exactly one real copy, move and
implicit conversion call, and two returned same-owner references. Real Native
ordinary compile/link/target42, false deleted-move semantic negative and actual
same-source Strict refusal. Header/typed/dependency/image proof and measured
work, matching installed positive only after actual source and producer gate.
No general stdlib/JSON/Strict completion or self-bootstrap claim.

Isolated source/test/observer/doc before CP45 immutable; not yet executed.

Actual static assertion count: 91.

## Actual selected source gate

First actual direct 5/5 on final CP45 matching Native CXC
installed-g1-cp45-expected-alternative-observer-runtime. Raw
/evidence/S40/receipts/selected-assignable-source. Actual compile
0.865179600 s, 91 assertions, ordinary Native typed acceptance, 15720 B
ELF object, 45 genuine dependency identities, 3019 B selected wrapper;
actual selected string and vector identities verified. Internal cxclinker
link 0.260130228 s, 10 objects/1084 relocations, 94 checked input sections,
365 checked input symbols, validated 28784 B executable. Target42
0.006518987 s, zero trait side effects, exactly one real copy assignment,
one real move assignment, one actual implicit conversion and two returned
same-owner reference identities. Deliberate deleted-move false assertion
actual rc1 0.214616575 s at false.cpp:7:1, no object. Same-source Strict
rc1 1.624909843 s with actual CXN0001 template proof refusal, no object.
No broad Strict, JSON or stdlib claim. Matching installed-positive only
once after actual joint, then one causal original main probe. No direct repeat.

## Matching actual installed positive

Actual installed-g1-cp46-writer-view-assign-tags-runtime selected trait wrapper
positive 3/3. Raw /evidence/S40/receipts/selected-assignable-installed. Actual
compile 1.238047793 s, 15720 B ELF, 45 genuine inputs, 91 assertions, 3019 B
byte-identical installed wrapper. Actual internal link 0.254709457 s,
10 objects/1084 relocations, validated 28784 B executable. Target42
0.010716749 s, zero trait side effects, same copy1/move1/conversion1/owner2.
No prior negative repetitions or speed ratio claim. Await sole causal original
CX main result; this is finite ordinary selected scope, not full self-bootstrap.

One actual original CX main with matching installed Native CXC advanced from
vendor json.hpp3929 assignment traits to json.hpp4045:24 std::is_integral
undeclared nested name. Actual 3.866059774 s compile rc1, one actual Native
compile, no object/link/target. Raw /evidence/S40/receipts/cx-entry-selected-g1-cp46-assignable.
No complete original source or product, no Native Strict selfhost generation.
