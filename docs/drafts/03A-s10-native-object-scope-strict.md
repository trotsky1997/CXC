# S10 Native fixed-field object lifetime/initialization scope (draft)

`native-object-scope-v1`, `fullStrict:false`: current Native-only
safe object subset, not full object-model or ABI/virtual dispatch/lifetime
coverage. All S01–S09 rules retained.

**Actual source type and layout.** A complete named nonunion,
non-template class with no bases, virtuals, user constructors/destructors,
default member initializers, hidden members, static state, pointer/reference
subobjects, bit-fields, overlap, packing, alignment extensions or unproved
effects is admitted only if each written field declaration has its actual
typed binding, owner class scope/entity and canonical scalar identity.
Verify its concrete DataMember chain, ordinal and field ownership in
source order (up to 1024 fields, the existing maximum physical fact count; each actual field charges the source node budget), not the written class name or a standard
library name whitelist. The class declaration AST does not hold a
direct binding; actual member binding scopes supply the exact ClassEntity.
Invoke existing Analyzer::object_layout once only after class shape is
eligible; consume actual cached layout, check actual byte width/offset,
nonoverlap and bounds. The driver consumes existing layout facts and maps
each admitted local's actual FunctionEntity/VariableEntity pair to its
actual lowered physical slot. No guessed offsets or name matching.

**Lifetime and field initialization.** A checked automatic class
object has either actual full aggregate braces with one existing typed
scalar conversion per field and no selected class copy/constructor, or
a nonconst trivial default-initialized object outside an active loop.
The latter has no implicit valid field values; actual LowIR CFG must
establish every accessed scalar region. Within repeated loops require
full explicit field initialization; no stale physical slot value
across local lifetimes. A trivial implicit default constructor (if
actually selected) has no runtime call proof; no other constructor,
copy/slicing, destructor or method effect is presumed safe. Explicitly
partial aggregate lists are legal C++ but outside this narrow Strict
policy until their actual omitted-field initialization effects are
admitted. Direct field-by-field stores to a fresh trivial object are
admitted once actual region CFG verifies relevant reads. Each admitted
object is recorded by actual source identity to the lowering/CFG gate.

**Access and escape.** Only a direct dot member whose base is a live
checked automatic object and whose actual selected VariableEntity
and DataMember ordinal/identity match that object's class is admitted.
The existing scalar conversion checker validates the member's actual
value type. Field write requires mutable owner/field and actual
same destination conversion. No object-valued copy, indirect pointer,
whole-object alias, reference binding to mutable or unproved member,
borrow escape, base conversion/slicing, virtual dispatch or unproved
object-call effect is admitted. Returning a typed field reference
from an automatic owner is a genuine lifetime escape (CX2004), not
merely a generic unsupported gate. Unsupported dynamic/user constructor
or destructor/slicing/union/copy/member-borrow scenarios are explicitly
rejected, not asserted invalid C++ or a checked runtime target.

`objectLayoutChecks`, `objectLifetimeChecks`, `memberAccessChecks`
count concrete checked classes, locals and direct syntactic member
read/write sites. `objectCallChecks` remains zero for this no-runtime
object-call scope. One shape/layout result per actual ClassEntity;
direct field ordinal check O(1) per access; membership via exact
actual entity; no second lookup. Actual lower region identity,
width, bounds and dataflow proof remain separate and mandatory.

References:
[dcl.init.aggr](https://eel.is/c++draft/dcl.init.aggr),
[class.init](https://eel.is/c++draft/class.init),
[basic.life](https://eel.is/c++draft/basic.life),
[class](https://eel.is/c++draft/class).
Tests: `dev/tests/native_strict_scope_unit.cpp` and
`dev/tests/native_strict_scope_cli.py`, object-* real source fixtures;
prior first-byte scalar aggregate is now an explicit legal positive,
and actual unsupported first-byte union preserves physical source
offset zero diagnostic instead. Real initialized, partial field store,
const field, loop-local full-init and two-distinct-owner positives;
real uninitialized/conditional field, copy, escape, unsupported union,
bitfield, selected ctor/dtor, virtual/slicing, repeated uninitialized
object and incomplete brace negative cases. No negative is executed
or may publish an accepted object. Actual receipt pending the unique
shared candidate compile and run.

## Actual exact S10 receipt

Initial actual Native CXC linked successfully in 166199.931ms. Initial
direct typed scope passed 143/143 (private compile/link/run 5.468s).
The first actual CLI ran the inherited legal cases, then rejected the
new double-owner positive at 3:5 in the actual LowIR projection, not
in source: source layout=1/lifetimes=2/member accesses=6, validated
LowIR=true, but `object field address escapes or access width differs`.
Actual typed load/store width flag IF_TYPED64 was being rejected as
unsupported, despite a closed direct field region. The genuine
projection correction accepts that actual typed flag only, preserving
exact access byte width/offset and no-escape checks. Combined with
current-stage layout work improvement, the final 2-TU actual shared
increment linked in 5802.509ms, exit 0. No scope-rule shortcuts or test
weakening.

Final exact current scope passed **143/143 direct typed units and
150/150 actual CLI** observations: 55 valid actual Native ELF,
internal CXC link and executable result; 75 real Strict rejections,
20 frontend rejections. No negative executed or published accepted
output. Final private unit link+run 5.566s, final CLI suite 3.448s.

| Actual positive | Layout | Lifetimes | Member sites | Physical regions | Field reads | Field writes | CFG nodes/edges/work/rounds |
|---|---:|---:|---:|---:|---:|---:|---|
| two distinct live owners | 1 | 2 | 6 | 4 | 4 | 6 | 46/45/60/15 |
| default object + explicit one-field store | 1 | 1 | 2 | 2 | 1 | 1 | 9/8/17/10 |
| const int/bool object | 1 | 1 | 2 | 2 | 2 | 2 | 18/17/25/8 |
| loop-local full fresh initializer | 1 | 1 | 1 | 2 | 1 | 2 | 25/25/40/14 |
| former first-byte class | 1 | 1 | 1 | 1 | 1 | 1 | 9/8/13/5 |

The first four actual runs returned 42, the former first-byte class
returned its expected 7. Zero runtime object call checks in every
accepted example, as specified, not fabricated ctor/dtor/virtual
coverage. Real CFG rejected untouched `box.tag` at 5:12 CXN1003
(regions2/read1/write1, graph9/8/17/10) and conditional `box.value`
at 5:12 CXN1003 (regions2/read1/write1, graph17/16/31/12).

Actual returned local member lifetime escape CX2004 at 4:12; object
copy unsupported 4:5, member borrow unsupported 4:5, union and
bitfield rejected 1:1, user constructor/destructor and virtual class
1:1, derived/slicing declaration 2:1, repeated uninitialized object
4:9, incomplete brace list 3:5. The first-byte union direct unit
verified actual physical source offset zero, not missing position.
Source unsupported cases publish no usable lowered runtime CFG or
accepted object. Initial failure, initial passing direct unit, final
unit/actual CLI and observation JSON preserved separately.
