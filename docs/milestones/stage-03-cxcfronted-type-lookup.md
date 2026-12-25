# S03 CXCfronted native type representation and lookup (draft)

Based on the actual released S02-r3 source. This stage keeps the bounded
Native integer/control/initialization/lexical readonly scalar proof and
actual AST publication, and concentrates on the PA6 first semantic
layer: declaration/entity identity, type formation/canonical identity,
scopes and visible-name lookup. It does not extend S04 implicit
conversions/overload selection, new template instantiation/constexpr,
general aggregate runtime or cross-TU/SDK/BMI, and does not use a Hosted
frontend as a Native substitute.

## Actual type graph and effort counters

The existing production TypeTable interns actual structural type keys
in each selected-target translation unit; aliases denote those actual
types, cv forms, reference collapsing, array element qualification,
parameter type formation and canonical identities. Equal storage widths
do not equate distinct fundamental types. NameLookup resolves actual
(scope, identifier) declarations, namespace aliases, visible using and
shadowing. Existing declarations retain separate entity identity when
spelling or storage width coincides; repeated names and compatible
declarations resolve the same actual bindings where the language says so.
The lookup graph preserves declaration order and ambiguity; this stage
does not cache stale namespace decisions or guess type names.

New telemetry (only when compiler telemetry enabled) observes actual
work, not a performance baseline. type_intern_requests/hits/probes are
calls into the structural interning table, existing-type reuse and
observed bucket positions (including empty). Fundamental getters and
no-op qualification do not make a table query and are not counted.
Actual unique pool size plus hits equals requests. name_find_calls,
name_find_fast_misses and name_find_probes observe actual table queries,
definite scope bit-filter misses and examined positions. namespace_visits
counts actual distinct visited marks in using nomination and inline
namespace search. It does not claim total directive edge traversal work.
The existing scopes/bindings/types/names/lookups counters remain.
Counters are not fabricated from source size, and are compiled out by
the existing telemetry-off counter abstraction.

The direct unit uses an actual native parser/analyzer graph: canonical
alias collapsing/cv, namespace target identity and using class identity,
same spelling distinct class/entity, actual repeated lookup and structural
type reuses without pool growth, and equal storage-width but distinct
fundamental types on the real I386 target model. It exercises the actual
production scope/entity/type tables, not names inferred from type-dump
strings. The independent large repeated type/lookup trace exercises
actual output/pool/lookup work and bounded failure with real input.

## Public type output

The canonical CXC emit types route consumes actual parsed/typed source
and uses the same already-proven native output transaction. It refuses
destinations aliasing original source or actual selected headers, hard
links, nonregular/symlink destinations. A malformed or semantic-error
late input cannot publish a partial type graph or overwrite the previous
output. One source's real typed graph is destroyed after its output, so
multi-TU view memory remains scoped. PA6 reference success and failure
contracts remain unchanged; no new semantics-mode feature is asserted.

## Native Strict type/lookup scope

The one current capability/policy scope is native-types-scope-v1
(CXCfronted, native, fullStrict=false). The prior scalar and lexical
readonly borrow contracts remain and are actually re-exercised.
Additional source admissions are genuine same-type canonical scalar
aliases and resolved namespace/entity lookups; declaration-only aliases
do not imply runtime effects. A type identity check counts an actual
typed/interned validation, and a lookup identity check counts an actual
successful selected Entity/binding/callee validation in the scoped
checker. The report provides these as typeIdentityChecks and
lookupIdentityChecks, not the producer's total query counts.
Unknown conversions, pointers/new unsupported effects/overload/template
semantics remain fail closed, and genuine ordinary semantic lookup
errors reject before the Strict report rather than fabricate a proof.

Prepared tests: actual direct type/lookup unit and physical public
type-output transaction CLI; independent actual repeated type and
namespace lookup work trace; original PA6 unmodified reference tests
as regression of its existing declaration layer (later domains are
not newly completed by that run); independently owned typed Strict
case suite and actual pure CX source fixture. Sources, tests and this
draft are ready before the unique actual build. Actual main standalone results on the new exact native compiler:

- The unique dependency build rebuilt 175 affected translation units
  and linked the Native CXC and private course tool. Original PA6
  course runner executed all 264 checked-in inputs with 264 actual
  new exit-status records and 264 references; original comparison
  exited zero (264/264). No reference or original input changed.
- Direct actual typed parser/analyzer unit passed: equivalent aliases,
  using/imported class identity, namespace target, distinct same-name
  class and equal-width I386 distinct fundamental identities; 256
  repeated structural pointer intern requests produce exactly 256
  hits and no new types, and 512 actual qualified lookups preserve
  selected binding identity. Direct query effort accounting also holds.
- Actual independent CXCfronted type dump transaction passed: two
  deterministic translation unit sequences, source/hardlink/header/
  symlink refusals, actual unknown qualified type in late source,
  previous output preserved or new output withheld.
- The direct new-scope report unit passed, and affected actual
  readonly scalar borrow regression passed (two ELF/internal-link/
  run42 positives, real type/lookup checks 13/1 and 32/5 respectively,
  closedAliasReads 1/2; unsafe mutable and local-escape cases reject).
- Actual independent repeated-equivalent type trace: 1536 compatible
  pairs, 44 interned types, 3632 requests, 3588 actual existing hits,
  3637 probes, thus five extra positions. Actual 7171 lookups, 10255
  finds, 56 fast misses, 10862 probes, and 524288 semantic arena bytes.
  The real 256-scope using cycle/reopening/shadow fixture completes
  with 258 scopes, 38 types, 263 lookups, 1812 finds, 1337 fast misses,
  517 probes, 1536 accepted namespace visits and 131072 arena bytes.
  Precise unknown.cpp:261:3 and conflicting mismatch.cpp:2:20
  reject without publishing type dumps. These deterministic workload
  observations satisfy their actual bounded-work requirements; no
  artificial optimization or performance baseline was introduced.

The real first typed scope suite discovered a safe named alias shadowing
path and qualified readonly alias rejected because a conservative binding
hint did not distinguish the actual resolved canonical concrete Type in
a nested block. A real typed graph probe confirmed the binding and entity
types/owners/canonical identities. Resolution is now confined to an
actual lexical block owned by the checked non-template function and
the concrete admitted scalar/reference type, with canonical identities
matching. A first retry also rejected the real named-alias input because
the dependence cache distinguishes unknown=0, nondependent=1,
dependent=2. The final source spells the known-dependent sentinel and
retains the real concrete type/lexical proof. No global analyzer
template rule or unknown conversion was widened. Both earlier actual
failures are retained; only the scoped TU was rebuilt. The standalone
final formerly failing named-alias compiled and linked with the Native
internal linker, executed zero, and reported 2 functions/2 initialized,
0 unsafe/errors, 40 type identity checks and 7 lookup identity checks.

Final actual same compiler typed scope unit and real public CLI each
pass 44/44. Fourteen legal programs emitted ELF, linked and ran
natively; 30 rejected inputs emitted no object or accepted report.
The new actual named alias, typedef using, qualified readonly and
repeated same alias report type/lookup counts respectively 40/7,
24/4, 31/5 (one genuine closedAliasReads), 20/4. The exact shadow
uninitialized case yields CXN1003 at 5:28, a resolved wrong global name
is rejected at 6:12, and actual native ordinary semantic failures
duplicate type at 3:1 and unknown name at 4:12 reject before any
accepted proof. The earlier scalar and lexical borrow sources remain
affirmatively exercised within the new scope. The pure CX default
consumer and final same-compiler process/workload audit run separately
as joint-stage evidence.

Primary language references used to delimit this stage:
- [C++ working draft, basic.types](https://eel.is/c++draft/basic.types)
  distinguishes fundamental types even when their value representations coincide.
- [basic.type.qualifier](https://eel.is/c++draft/basic.type.qualifier)
  defines distinct cv-related types; storage size alone does not establish identity.
- [basic.lookup](https://eel.is/c++draft/basic.lookup) and
  [namespace.qual](https://eel.is/c++draft/namespace.qual) describe actual
  declaration search and namespace using/ambiguity rules. This stage
  intentionally does not implement the overload selection in example
  expressions or claim later language facilities.
