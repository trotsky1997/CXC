# S03 Native canonical type and named lookup identity proof (draft)

The S03 PA6 Strict slice consumes the actual Native typed semantic graph.
The published S02-r3 scoped borrow, source identity, scalar initialization
and S01 literal arithmetic policies remain in force. An admitted scalar
or readonly scalar reference must carry actual interned canonical and
unqualified type records. A declaration's binding and entity must agree
canonically, and each admitted identifier read must refer to the actual
active local/parameter entity with the same semantic value/referent type.
Parameter reads must belong to the checked function scope. A direct call
must reach a checked same-TU concrete definition and its actual selected
function result type must agree with the expression's typed result.

Native analyzed `using Alias=...` and typedef declarations may establish
scalars (including legitimate top-level const) or already supported const
scalar lvalue-reference types. No nontrivial aggregate, pointer, volatile,
atomic, aligned or dependent alias is admitted. Creating an alias is not
proof of a reference lifetime: a subsequent readonly binding still needs
the same immutable automatic owner, real canonical referent identity,
lexical enclosure, and closed LowIR initialization proof. Named namespace
aliases and simple qualified using-declarations perform no runtime access;
Native semantic lookup must already have resolved the declaration.
Their later uses must pass the selected entity and canonical identity
checks; unresolved names, conflicting type redefinitions, or attempts to
substitute a same-spelled nonlocal object fail closed. Repeated same-type
alias and same-target namespace alias declarations remain legal. Arbitrary
using directives, dependent/pack using declarations, extensions that omit
missing names, general conversions, overload proof, templates, and
aggregate operations are not added in this stage.

`native-types-scope-v1` is a bounded scope, not full Strict.
`typeIdentityChecks` counts actual successful interned type record
validations used by this proof (not distinct types or all frontend work),
and `lookupIdentityChecks` counts successful typed alias binding and
selected active local/parameter or direct-definition identity checks.
Namespace alias/using-declaration ASTs do not attach a selected binding,
so the declaration itself is not counted as a successful typed lookup;
actual later uses supply that evidence. The separate CFG initialization
obligation and readonly alias-read counters are preserved.

The direct parser/typed-semantic unit and independent actual Native CLI
fixture cover namespaced aliases and qualified calls, typedef and using
imports, qualified const-reference aliases, repeated legal aliases,
shadowed indeterminate storage, unsupported volatile/pointer aliases,
actual nonlocal selected identity, duplicate different-type aliases and
unresolved qualified names. Genuine frontend rejections must never emit
an object or an accepted safety report; their actual Native diagnostics
are preserved instead of inventing a Strict rule code. Accepted sources
must produce real ELF and link/run through Native CXC; negative sources
are never executed. The previously accepted S02 and S01 cases remain in
the same scope suite. The first actual matching compiler exposed a real false rejection on a
nested alias declaration and its object, and a qualified readonly alias
inside another block. A separate Native typed fact probe confirmed that
each affected binding/entity shared exactly the same interned canonical
scalar or reference type; `Binding::dependent` alone was set because
`Analyzer::declare_in` marks every block declaration conservatively.
The corrected proof resolves only this block marker when the actual
binding belongs to the currently checked non-template function's own
lexical descendant, its declared scope is the entity owner and its type
is concretely scalar or scalar-reference with no known dependence. It
still requires matching canonical Native type identity and all existing
admission and initialization/lifetime checks. No template or opaque type
is admitted and neither originally safe positive was changed. The `Type::dependence` cache uses 0 unknown, 1 no, 2 yes. An actual
fundamental scalar or reference to one supplies a concrete structural
proof even if that cache is unknown; an explicitly dependent type is
never admitted. The final original named-alias positive compiled, linked
and executed through Native CXC with exit 0 (40 actual type checks, 7
lookup identity checks, two checked functions and initialization
partitions, zero errors and unsafe operations).

Final exact matching Native compiler: 44/44 direct typed unit and 44/44
actual public CLI cases passed. Fourteen admitted programs produced ELF,
linked and ran natively (the S01 literal addition still returned 42).
Thirty rejected compilations emitted no object and no accepted report.
The new positive actual work counts (type identity / lookup identity)
were: named-alias 40/7; typedef-using 24/4; qualified-readonly 31/5, plus
one closed alias read; repeated-same-alias 20/4. These count actual
constant-time checks of existing interned records or selected entities,
not reconstructed lookup queries or unique types; the existing Native
semantic lookup remains authoritative. Shadowed uninitialized storage
was CXN1003 at 5:28 (`unsupported: false`); same-spelled nonlocal qualified
object read was CXN0001 at 6:12, volatile alias at 3:1 and pointer alias
at 2:1. Native frontend rejected duplicate different-type alias at 3:1
(`typedef redefinition with a different type`) and missing qualified name
at 4:12 (`undeclared name`) with neither ELF nor accepted report. The
original initially rejected safe source was unchanged; no template or
conversion/overload work was added.

Language anchors: https://eel.is/c++draft/dcl.typedef ,
https://eel.is/c++draft/namespace.alias , https://eel.is/c++draft/namespace.udecl ,
https://eel.is/c++draft/basic.lookup , https://eel.is/c++draft/basic.scope .
