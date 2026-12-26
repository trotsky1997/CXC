# S40 Native-owned elementary iterator prerequisite (partial only)

The actual CX entry after the corrected project include classification
requires the vendored nlohmann/json.hpp's first <algorithm> include.
The existing CXC sdk/libstdcxx/cxlib/algorithm still unconditionally
uses include_next <algorithm>; the freestanding <array> implementation
also requires absent compare, iterator, type_traits and utility. The
existing vendor header has 44 distinct textual include names including
conditional branches, not 44 necessarily selected dependencies. Its
own direct uses include find, find_if, all_of, and none_of; installing a
forwarding shim or an empty algorithm file would not supply these.

This scoped prerequisite implements those four real elementary generic
operations in the owning CXC runtime header cx/algorithm_primitives.hpp.
No dependence on hosted headers or allocator, and no change to existing
std-facing overlays or installer. Each operation follows the ordinary
input-iterator valid-range precondition, traverses once, tests only as
many elements as necessary and terminates at the first decisive
element. Empty ranges do not dereference anything or invoke the
predicate. The template works on input iterators supporting the used
operations; there is no runtime bound inferred merely from the
iterator type. The later complete freestanding algorithm header can
reuse these operations, but this is not a full <algorithm>, standard
library conformance claim, installed SDK selection, or completed
vendor/source closure.

The focused actual Native ordinary fixture uses two distinct pointer
element types, const input, two distinct callable types, present/
missing/empty cases, vacuous predicates, and physically measured
short-circuit predicate calls checked by the executable itself.
The current selected Native compiler must produce real typed template
instance and source dependency facts, a real object, accepted internal
link proof and the executable must return 42 upon successful assertions.
The same source is a deliberate Strict rejection test; arbitrary
pointer-range/callback effects are not covered by this new algorithm
header, and there is no implicit ordinary fallback. Actual raw process
trace, compile/link/run timing, typed/dependency reports and failure
diagnostic are retained. No host compiler/linker used. Results are
recorded after the actual run; S40 dual self-bootstrap remains blocked.

## Actual focused result

The unchanged exact scoped fixture passed on the current real installed
Native CXC (0.909620331 s outer / 0.830496917 s instrumented inner).
The ordinary compile (0.193731701 s) emitted 4,248 object bytes and
five actual instantiated template entities; the actual typed traversal
reported 372 walk nodes, 629 type requests/29 type rows, 124 entity
requests/25 entity rows, 18 declarations, 212 expressions, 165
conversions, 13 direct calls and one dependency. Actual source plus
header dependency evidence was 3,148 input bytes, two physical
identities and one include probe. The internal linker (0.195151061 s)
validated actual inputs and image: two objects, one SDK archive (two
decoded/zero selected members), 13 sections, 17 symbols, 29
relocations, and an 8,192-byte executable. The actual target returned
42 (0.014941930 s), validating all 13 case checks and exactly 26
predicate calls across success, failure, and empty ranges. Each of the
four actions had exactly one observed execve, with no execveat,
external compiler/linker, or connect.

The identical original source in Strict mode exited 1
(0.323123342 s), produced no object, and reported 34 actual complete
structured diagnostics (CXN0001). These include template declarations
outside concrete function proof at the four header definitions,
scalar-field object/assignment coverage failures, pointer operands
outside scalar scope and call targets without a concrete checked body.
This actual refusal confirms the bounded ordinary result is not a
Strict generic-iterator proof. The real vendor <algorithm> admission
and dual self-bootstrap remain unsatisfied.

## Affected output-iterator prerequisite extension

The real vendor also calls unary transform at lines 4965, 4982, 5078,
5098, and 5172, copy at 5865 and fill at 19568. The same independent
kernel now owns these three operations with proper ordinary
preconditions. Each uses one pass and only the actual input extent;
copy and unary transform return the advanced output iterator; fill
writes only the selected range. Valid writable destination capacity is
the caller's responsibility, not inferred by this ordinary API. Copy
does not allow the destination to begin inside the source range; unary
transform allows exact in-place operation with a non-invalidating
callable. No partial std façade or installation is introduced.

The single affected combined fixture retains the previous 13 real
checks and adds seven for heterogeneous pointer copy, empty copy,
bounded fill and empty fill, unary mapping via an actual custom output
cursor, empty mapping and exact in-place unary mapping. Sentinels
check no out-of-range writes. The actual custom cursor counts
increments independently; the actual unary callable counts evaluations.
The executable must check 20 cases, 26 predicate evaluations, 12 unary
evaluations and six increments before returning 42. The same exact
current header and full fixture are compiled under Strict only as a
refusal control; pointer/output and arbitrary callable effects are not
claimed as proven. Earlier physical results remain separate; the
changed header justifies one affected combined gate only.

Remaining concrete algorithm requirements include vendor
reverse (17507) and lower_bound with a heterogeneous comparator
(12290), which depend on correct iterator swap and traversal/distance
semantics. Header prerequisites still include real iterator/utility/
type-trait facilities. Their existence and the successful elementary
kernel do not supply the complete vendor standard-library closure.

### Actual affected output result

The exact combined gate passed on its first affected attempt
(1.033867589 s outer / 0.894459337 s instrumented inner).
The genuine ordinary Native compile took 0.268601821 s and produced
7,760 object bytes; typed facts recorded nine actual instantiated
template entities, 836 walk nodes, 1,723 type requests/50 type rows,
240 entity requests/47 entity rows, 34 declarations, 569 expressions,
493 conversions, 21 direct calls and one dependency. The actual
dependency observation was 6,397 input bytes / two identities / one
include probe. Internal link (0.161116316 s) validated two objects,
one SDK archive with two decoded/zero selected members, 20 sections,
24 symbols and 44 relocations, producing an 8,192-byte image. The
actual target returned 42 (0.013821323 s) after checking all 20 cases,
26 predicate calls, 12 unary calls and six custom cursor increments.
The corresponding actual Strict compilation exited 1 (0.361888931 s)
with 55 complete CXN0001 diagnostics and no object. Each of the four
observed actions had exactly one actual execve, no alternate tool or
network connect. This is real ordinary generic and output-iterator
work, not a Strict approval or completed standard header.

## Affected forward/bidirectional iterator prerequisite extension

The same dependency-free algorithm kernel now owns positive
forward_distance/advance_forward with a representable nonnegative
reachable extent, optimized raw-pointer overloads, a move-based swap
for writable lvalue elements, bidirectional reverse, and lower_bound
with an explicit heterogeneous comparator. For a valid forward range,
distance uses one traversal; lower_bound then makes logarithmic
comparisons with linear aggregate forward increments, versus
constant-work raw-pointer distance/advance. The kernel does not claim
negative displacement, arbitrary iterator-category discovery, proxy or
ADL swap customizations, default-comparator overloads, checked lifetime/
range proof, or the complete standard interface. Move swap requires
actual movable assignable lvalues; reverse never swaps the center in an
odd range. Lower_bound requires the actual range partitioned by the
provided comparator and returns its first false or end.

The unchanged preceding 20 checks remain in one affected fixture.
Thirteen added checks exercise raw pointer optimized semantics,
forward cursor actual distance/advance and empty behavior; lower_bound
of a record array using independent heterogeneous int keys, including
first duplicate, interior, absent above range, and empty; actual move-
only element swap (deleted copying); custom bidirectional cursor odd
subrange with conserved sentinels, empty and singleton, and actual even
unsigned pointer range reversal. Exact asserted work now includes 31
forward cursor increments across the direct and search checks, eight
lower_bound comparator calls, three move operations, and two forward/
four backward increments plus four dereferences through the actual
bidirectional cursor. No complete std interface or arbitrary
iterator/Strict guarantee follows. The combined actual Native ordinary
compiler/linker/target and same-source Strict refusal are the only
affected gate. The actual previous accepted results remain separate.

### Actual affected ordering result

The exact combined gate passed on this first affected attempt
(0.926351886 s outer / 0.861648906 s instrumented inner).
The genuine ordinary Native compile took 0.235357983 s, emitted
18,744 object bytes, and recorded 18 instantiated template entities,
1,629 typed walk nodes, 3,192 type requests/110 type rows, 494 entity
requests/120 entity rows, 91 declarations, 1,062 expressions, 867
conversions, 40 direct calls and one dependency. The actual source
and kernel dependency evidence observed 13,729 bytes, two physical
identities and one include probe. Internal link (0.164064339 s)
validated two objects, one SDK archive, two decoded/zero selected
members, 44 sections, 50 symbols and 95 relocations, producing a
12,288-byte executable. The actual target returned 42 (0.014410754 s)
after validating all 33 cases, 26 predicates, 12 unary operations,
six output cursor increments, 31 forward cursor increments, eight
lower_bound comparisons, three move-only element operations, and
two forward/four backward/four dereference bidirectional events.
The same exact source under Strict exited 1 (0.354441582 s) with 64
complete CXN0001 diagnostics, zero omitted and no object. Each of
the four actual actions had one observed execve, with no alternate
tool or connect. The ordinary prerequisite is real; no full vendor
header or Native Strict self-bootstrap acceptance is inferred.

## Affected binary search and stable remove prerequisite extension

The actual vendor uses binary_search at line 12028 with default
ordering and remove at 19567 to compact a number buffer. The same
owned kernel now implements default and explicit-comparator binary
search using the already tested lower_bound, then at most one
reverse-direction comparison (no dereference when at end).
Stable remove finds the first rejected element, traverses the
remaining range once, and moves only retained elements after that
gap via the separately proven owned utility_core.hpp move cast.
The caller must keep the compared value stable during compaction.
Return is the retained prefix's end, without destruction or
container-size publication; the tail is valid but unspecified.
The actual owned header dependency closure now includes utility_core
and type_traits_core, not any host library.

The single affected fixture retains the prior 33 checked cases and
adds nine, including default present/absent/empty/past-end, explicit
heterogeneous forward cursor present/absent/empty and exact eight
comparisons/22 increments, actual stable scalar compaction with
sentinels, unchanged/all/empty ranges, and actual move-only element
compaction with deleted copying and exact six equality comparisons/
two moves through retained values. The final target checks 42 cases
(the last failure uses distinct status 43, not success 42). Typed and
physical dependency receipts must show all three actual kernel and
utility/trait headers; same exact source Strict refusal remains
required. Existing partial results remain separate.

The direct vendor lexical inventory of actual algorithm calls now has
owned corresponding elementary kernels for find, find_if, all_of,
none_of, copy, fill, transform, reverse, lower_bound, binary_search,
and remove. This is precisely not a complete ISO <algorithm>:
overload/category/customization/constrained/ranges/parallel families
and the independent standard utility/iterator/type-trait/array and
other vendor closure remain unimplemented or unproven. The actual
future explicitly selected Native-owned std-facing bridge must
advertise a finite recognized API, use these same implementations,
never include_next a hosted header, and fail unresolved operations
as absent; no vendor acceptance or Strict generic body proof follows.

### Actual affected search/remove result

The first invocation (0.394613389 s outer) completed the genuine
ordinary Native compile successfully and persisted the real object,
typed and dependency receipts. The observer then rejected its
incorrect guessed >=23 template-instance threshold. The actual
producer emitted 22 identified instantiated function records. The
corrected observer tests the exact name multiset, defined function
and primary entity identity, including binary_search twice and remove
twice, rather than guessing a count from source syntax. The persisted
actual compile/object were audited and reused; only the remaining
internal link, target and Strict refusal were actually invoked.
The resumed gate passed (0.819597552 s outer / 0.745197700 s inner);
the original execution's compile duration was not retained, and is
reported unavailable, not inferred from outer timing.

The real typed facts recorded 22 actual templates, 2,288 walk nodes,
4,289 type requests/156 type rows, 694 entity requests/197 entity
rows, 157 declarations, 1,412 expressions, 1,138 conversions, 52
direct calls and all three selected header dependencies. Physical
dependency facts observed 23,273 bytes, four identities and three
include probes. Native emitted a 28,080-byte object. The actual
resumed internal link (0.195025549 s) validated two objects, one SDK
archive (two decoded/zero selected members), 63 sections, 70 symbols
and 145 relocations, yielding a 16,384-byte executable. Actual target
returned 42 (0.017824379 s), validating all 42 checks, prior work,
22 binary-search forward increments/eight comparisons and two
move-only compaction moves/six equality comparisons. The same exact
source Strict action exited 1 (0.447834577 s) with 64 complete
CXN0001 diagnostics, zero omitted, no object. All four raw original/
resumed actions each executed exactly one observed executable with
no execveat or connect; no repeated compile was performed. This
extends the genuine ordinary kernel, not full standard compatibility
or a completed Strict bootstrap.
