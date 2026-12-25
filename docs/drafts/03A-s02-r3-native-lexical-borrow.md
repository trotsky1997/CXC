# S02-r3 Native lexical reference and readonly alias proof (draft)

This extends the published S01-r2 typed scalar envelope, preserving its
literal addition proof and independent initialization requirement. A direct
const lvalue view of a previously declared, immutable automatic scalar
owner is admitted only when a real semantic reference binding establishes
no temporary or user-defined conversion, the scalar type agrees, and
that actual owner scope encloses the view. Each explicit compound and
implicit if-substatement block has a traversal frame. Local semantic
entities leave the active set at its end; reference reads recheck the
active immutable owner identity rather than text names. Shadowed owners
remain distinct. No reference may outlive the owner through admitted calls
or assignment; all function boundary references remain outside this
admission. Mutating through a reference is not admitted. A const view of
mutable storage is also unsupported even if a particular use is safe; this
stage does not prove mutable loan/ending rules, alias chains, temporary
lifetime extension, storage beyond automatic scalars, aggregates, or
interprocedural alias/effect propagation.

An actual native typed return of an automatic local, its reference, a
by-value parameter, or a reference-bound temporary diagnoses CX2004 at the
returned expression. Unproved origins and unsupported operations diagnose
CXN0001, not a fabricated lifetime violation. Native LowIR must also prove
closed readonly alias reads and initialization; absence of a typed finding
alone is insufficient. Public reports advertise `native-borrow-scope-v1`,
`fullStrict: false`, genuine `closedAliasReads` and initialization counts.
Reference escapes, all unproved mutation cases, and malformed or unsafe
inputs never publish an object. None of the negative programs execute.

Unit fixtures consume the actual parser plus semantic analysis, independent
of the public Native object compile/link/run/report probe. The probe
includes immutable local view, nested lifetime and shadowed declarations,
branch-specific owners, direct/alias/temporary/parameter/nested escape,
unknown reference parameters, mutable storage and unproved alias chains,
and a borrow of an indeterminate self-initialized owner, as well as the
S01 typed arithmetic and CFG initialization contracts. No aggregate or
future active-alternative policy is imported.

Language anchors: https://eel.is/c++draft/basic.scope.block ,
https://eel.is/c++draft/basic.life , https://eel.is/c++draft/dcl.init.ref ,
https://eel.is/c++draft/stmt.return .
Final actual matching S02-r3 Native compiler: all 31 direct parser/typed
semantic cases and 31 independent public compile/link/run or rejection
cases passed. Nine admitted programs produced real ELF and linked and
executed natively; the S01 literal arithmetic proof retained its 42 exit.
The four readonly admission examples produced genuine independent
`closedAliasReads` counts: simple local 1, nested scope 1, lexical
shadowing 3, and alternate branch scopes 2. Shadow and branch cases each
checked two concrete reference declarations. Twenty-two rejected object
attempts emitted no object. Five actual escaping references produced
CX2004 at 4:12 (local), 5:12 (alias), 3:12 (temporary and by-value
parameter), and 6:16 (nested scope). Unknown mutable-owner, mutable-view,
reference-chain and temporary-extension cases remained CXN0001; no unsafe
example was executed. The self-initialized-owner negative had one actual
closed alias read and an independent CFG initialization failure CXN1003
at 3:21 (`unsupported: false`), proving alias admission does not bypass
initialization. All positive reports carried zero unsafe/error counts,
real initialized-function counts, `native-borrow-scope-v1`, and
`fullStrict: false`.

Source identity correction: physical source offset zero is a real first
byte, including a class-key at `main.cpp:1:1`. The location sentinel is
`UINT32_MAX`, matching the actual SourceFiles no-location contract. The
typed checker retains zero for the real class declaration and only uses
the absent sentinel for a proof without a source point (no checked
definitions). The independent direct unit and actual Native object-report
fixtures distinguish first-byte unsupported aggregate declaration 1:1 from
a locationless no-definition rejection 0:0. A first-byte scalar program
remains a real positive. None of the changes admit aggregate operations.
Final matching Native location-tranche actual results: 34/34 direct typed
unit and 34/34 independent public CLI cases passed. The real first-byte
class declaration is CXN0001 at 1:1, its raw typed source location is 0,
and no object is emitted. The no-definition proof is CXN0001 at 0:0,
with raw UINT32_MAX, also no object. The first-byte safe scalar produces
ELF and executes with exit 0. Ten total safe programs ran natively and
24 rejected compilations published no object; all earlier 31 cases were
retained. Aggregate admission remains unsupported.
