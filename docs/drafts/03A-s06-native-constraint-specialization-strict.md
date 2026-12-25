# S06 Native selected constraint and explicit specialization proof (draft)

This stage extends the published S05 concrete typed function-instance
proof while retaining the S01–S04 scalar, lexical reference/borrow,
canonical type/lookup, conversion and selection safety envelope. Native
concept declarations perform no runtime emission and are not themselves
counted as safety-checked bodies. The current admitted template heads
remain plain type-only (including an actual type constraint), non-pack,
non-default function templates. A written head constraint, constrained
type parameter or trailing requires only declares an obligation; textual
predicate spelling is never accepted as proof of its satisfaction.

The actual selected concrete `FunctionEntity` has the real associated
semantic `ConstraintPredicate` from its registered primary's `TemplateHead`
and the Native specialization producer's actual satisfied (not dependent
or unknown) result for its exact typed arguments. Strict does not rerun
constraint satisfaction, normalization or overload candidate ranking.
Where the Native producer actually completed normalization for selection,
its normalized node and `FactState::Done` are observed as an independent
fact. Simple satisfied constraints need not trigger subsumption; no
normalization is reported merely because a predicate had a true result.
Missing, unresolved, in-progress or unproved associated constraint is
unsupported; the ordinary Native frontend rejects a disqualified or
ambiguous selection before Strict accepts any artifact.

An implicitly instantiated function still needs the demanded, completed
actual typed cloned body distinct from the generic primary; each actual
instance entity is scheduled once. An explicit same-TU concrete function
specialization instead needs its real `explicit_specialization` identity,
registered actual primary and concrete scalar argument types, and its own
source-defined analyzed body, exactly identified by the Native entity and
source definition. Its root body is checked once (also if externally
emitted); a later selected call must still pass actual concrete parameter
and conversion proof. If a primary is constrained, even a source-defined
specialization needs its true associated constraint evidence. No member
or class object proof, arbitrary constexpr support, generic unsafe body
waiver, or later-stage specialization runtime coverage is added.

Reports advertise bounded `native-constraint-scope-v1`, `fullStrict:false`.
`constraintSelectionChecks` counts selected actual complete typed calls
with genuine satisfied associated predicate evidence;
`normalizedConstraintSelectionChecks` is the subset whose actual producer
normalization is complete and non-null. `specializationChecks` counts
actual distinct explicit concrete function specialization bodies checked.
The S05 instance/call/reuse counts are preserved and explicit source
specialization is not mislabeled as a cloned implicit instance. Reading a
recorded predicate proof at repeated selected calls does not evaluate the
constraint again. The independent actual Native LowIR initialization gate
remains mandatory; constraint success is not a waiver of body safety.

The direct Native parser/semantic unit and actual public Native CLI probe
constrained type parameters, head and trailing requires, composed concept
subsumption with an observable selected winner, explicit and constrained
specialization with distinct actual executable results, unsafe concrete
selected instance and specialization bodies, forbidden pointer template
argument, escaping reference, and native unsatisfied/ambiguous call
failures. The earlier 72 inherited cases remain; legal cases must produce
Native ELF and execute, all rejected cases no object or accepted report.
Negative examples never execute. Actual final matching Native compiler passed 84/84 direct typed unit and
84/84 independent actual public CLI cases on the first shared build.
Thirty-one legal programs produced actual ELF, linked and executed
natively; 53 rejected programs emitted neither object nor accepted report.
Actual constraint selection / completed normalized selection / concrete
explicit specialization body checks were: constrained type parameter
2/0/0 with one instance reused once; head requires 1/0/0; trailing requires
1/0/0; composed-concept subsumption 1/1/0 (actual distinct winner produced
42, not the less constrained result); plain explicit specialization
0/0/1 with one separate unsigned implicit instance; constrained explicit
specialization 1/0/1, with zero implicit instances. An ordinary satisfied
predicate did not fabricate a normalization count. No extra constraint
satisfaction or normalization query was performed by Strict.

The true selected satisfied constrained instance with indeterminate
storage and the source-defined explicit specialization with indeterminate
storage each gave independent CXN1003 at 5:12 (`unsupported:false`), even
though their actual selected/body identity was present. The concrete
constrained reference escape gave CX2004 at 5:12. A satisfied predicate
with unsupported pointer template argument gave CXN0001 at 6:12 and zero
instance checks. Genuine unsatisfied constraint and incomparable viable
constraint alternatives were rejected by Native frontend respectively as
`no viable function for the call` at 4:21 and `ambiguous call to overloaded
function` at 6:21, without object or accepted safety report. No negative
example was executed. All 72 inherited cases passed.

Actual measured work/time from these same executions: the private direct
unit host compilation, link and 84-case run took 5.500 seconds wall
(4.249 user, 1.235 system); public Native CLI compile/link/run/reject
workload took 2.159 seconds wall (1.554 user, 0.605 system). The sole shared
compiler build recorded 189 affected CXX translation units in 163189.712 ms.
These durations describe performed work, not per-predicate latency or
benchmark estimates; no further compilation was added for timing.

Language anchors: https://eel.is/c++draft/temp.constr ,
https://eel.is/c++draft/temp.constr.normal ,
https://eel.is/c++draft/temp.constr.order ,
https://eel.is/c++draft/temp.expl.spec .
