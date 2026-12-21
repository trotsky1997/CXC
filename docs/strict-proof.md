# Checking the CXC Strict rules with Lean 4

The developer-only [Lean project](../formal) checks a small typed effect
language. Its central result is [`Strict.validated`](../formal/Strict/Validator.lean).
If the public checker accepts, **every finite path** has a legal execution
that preserves the ownership and loan invariant. This includes either arm
of every branch, nested grants and any finite number of loop iterations.
The theorem is about the supplied effects. Translating C++ into complete and
accurate effects remains a compiler obligation.

The design borrows the separation of syntax checks, initialization analysis,
live loans and runtime preconditions from [Safe C++ D3390, sections 2.1, 2.2
and 4](https://safecpp.org/draft.html). CXC retains ISO C++ syntax. Callers
select the policy with compiler options and use
`[[cx::unsafe("pointer_deref")]]` or `[[cx::unsafe("ffi")]]` on a compound
statement. The syntax follows [C++ scoped attributes](https://eel.is/c++draft/dcl.attr.grammar).
An implementation that ignores an attribute provides no corresponding
enforcement. See the [CXC handbook](../manual/safety.mdx) for the shipped policy.

## Reproduce the checks

The project pins **Lean 4.32.2** and uses only libraries from that toolchain.
It needs no Mathlib checkout. The SDK, driver and programs compiled by CXC
have no Lean dependency. With that Lean toolchain, Lake and Python 3 on the
path, run these commands from the repository root.

```sh
python3 sdk/tests/proof/run.py --model-only
python3 sdk/tests/proof/run.py --cxc "$CXC_HOME/bin/cxc" --iso-cxx g++ --json /tmp/proof.json
```

Use a hosted CXC SDK with its library search path set as for a normal CXC
build. Substitute `clang++` for `g++` to check the same sources with Clang.
The runner performs syntax checks only. It never executes a negative sample.
The optional JSON contains each input, emitted C++ source, expected decision,
compiler status and CXC events.

[Fixtures.lean](../formal/Strict/Fixtures.lean) prints ISO C++23 from the
same command trees used by the Lean checker. The printer fails on unsupported
shapes. The runner first checks each model decision against an explicit
expectation and replays every serialized input with the standalone checker.
It then requires a successful reference compilation with
`-std=c++23 -pedantic-errors -fsyntax-only -Wno-attributes`. CXC runs on the
identical source with `--strict` or `--verified`, `-fcx-unsafe-categories` and,
for the bounds and arithmetic cases, `--portable`. The runner compares exit
status, policy, scoped grant categories, diagnostics and summary. A
`-Werror=conversion` failure can leave the CXC safety error count at zero.
Always check the process status as well.

The corpus has 95 samples, 42 accepted and 53 rejected. The additional
[29 transfer cases](../formal/Strict/MovementCases.lean) generate a typed
query and C++ from one description of the call, source and subsequent use.
The printers and compiler are outside the proof. Agreement on a corpus
gives regression evidence for those programs only.

## Replay a typed input

`Check.lean` takes newline-delimited JSON from a file or standard input.
The following input asks to read an initialized owner. Changing its phase
to `empty` should give a negative decision.

```sh
cd formal
lake build
lake env lean --run Check.lean - <<'JSON'
{"mode":"strict","initial":[{"phase":"live","extent":1,"readers":[],"writer":null}],"program":{"step":{"root":0,"op":"read"}}}
JSON
```

The checker exits with 0 for all accepted, 1 if any query is rejected, or 2
for a malformed or empty stream. The typed format follows
[Wire.lean](../formal/Strict/Wire.lean). For examples of every generated
shape, run `lake env lean --run Cases.lean` and inspect each row's `query`.
The decoder rejects missing or unrecognized fields on round-trip. Input
grants cannot be supplied by the caller. The checker starts with none.
Use this format for offline regression tests on small trusted fixtures.
It is an internal interchange format, with no new C++ grammar or production
compiler stage.

## What the proof covers

| File | Checked property | Assumptions or limits |
| --- | --- | --- |
| [Core](../formal/Strict/Core.lean) | `allows_iff` relates executable guards to declarative `Legal`. `preserves` maintains unique reader slots, writer exclusivity and live ownership. | Each storage root is canonical. Overlapping locations must share a root. |
| [Validator](../formal/Strict/Validator.lean) | `wellFormed_iff` checks the entry invariant. Ended loan slots cannot immediately be read. | A slot may be reused only after all references to its previous binding are dead. |
| [Analysis](../formal/Strict/Analysis.lean) | `sound` relates the checker to independent `Path` and `Safe` relations. Every path reaches a state in the computed output set. | A loop certificate is checked for entry and closure. Missing or overly broad certificates can cause conservative rejection. |
| [Boundaries](../formal/Strict/Boundaries.lean) | `reject_bad_path` rules out acceptance if one path has no legal run. `Safe.authorized` requires a matching local grant for each raw action. Verified mode rejects even unused grants. | Raw actions model audited reads with no hidden changes to tracked state. They transfer responsibility for pointer validity and foreign preconditions to the reviewer. |
| [Numeric](../formal/Strict/Numeric.lean) | `Numeric.check_iff` proves endpoint tests equivalent to obligations for every represented value. It covers sums, lossless narrowing, shift counts, zero divisors and signed minimum divided or reduced modulo minus one. | Supply sound inclusive operand intervals, promoted types, target extrema and width. Intervals must be nonempty. No inference about unmodeled conversions or floating point follows. |
| [Movement](../formal/Strict/Movement.lean) | `may_consume_rejects_read` rejects immediate reads of every possible source of a consuming operation. `copy_preserves` and `restore_unique` prove state preservation on copies and restoration by full assignment. | The selected formal, payload slot, move characteristics and source roots are frontend inputs. A reference used to transfer a whole object names its canonical source. |
| [Protocol](../formal/Strict/Protocol.lean) | `exactly_once` proves one successful acquisition and one close on every finite exit for a designated handle under `checkClosed`. Only acquisition, read and close may operate on that root. | An additional candidate policy. Include cleanup edges and distinguish failed acquisition. There is no termination or liveness guarantee. |
| [Parallel](../formal/Strict/Parallel.lean) | `two_tasks` proves both independent runs legal and excludes every same-root access pair involving a possible write. Opaque operations fail this check even with a grant. | An additional sufficient rule for two tasks. It requires complete effects, shared root identities and disjoint storage for distinct roots. It does not model a scheduler, atomics, lock protocols or the full [C++ memory model](https://eel.is/c++draft/intro.races). |

A cell can be empty, live, spent or retired. A consuming call moves a live
owner to spent. Assignment restores a spent owner. Scope exit retires a root.
The model tracks the source of a move to a sink. A cast to an xvalue alone
has no consuming effect. Borrow slots are qualified by their root. A shared
loan excludes writers. A mutable loan excludes both other loans and direct
owner reads. A potential reallocation, consuming call or lifetime end
requires all loans to have ended. An index with range `[lo, hi]` needs
`0 ≤ lo ≤ hi < extent`. The theorem `actual_index_safe` then applies to any
runtime index inside the supplied interval.

The checker keeps both possible worlds at a branch and checks the continuation
for **all** of them. A loop provides a finite set of possible header worlds.
Entry must belong to it and every body result from every member must stay
inside it. `Path` ignores the certificate and permits arbitrary finite loop
unrollings. The proof proceeds by induction on those paths. This reference
algorithm can grow exponentially at joins. It is suitable for small models.

## Find counterexamples before changing the compiler

Run `lake env lean --run Explore.lean` inside `formal`. The bounded search
uses three initial worlds and thirteen actions, including an empty step.
With this alphabet the permissive join differs from the checked join on
714 of 6,591 triples. A body passes once and fails on the second iteration
in 59 of 507 two-action cases. These are counts for the model only.

[Counterexamples.lean](../formal/Strict/Counterexamples.lean) includes
machine-checked witnesses and the repairs.

| Candidate | Witness | Repair |
| --- | --- | --- |
| Accept if one predecessor permits the continuation | `int x; if (flag) x = 9; return x;` | Require initialization on every predecessor. The path that skips assignment independently prohibits acceptance. |
| Check only the first iteration | A loop repeatedly moves from the same string into a local sink. | Require closure at the loop header. The two-consumption path rules out **every** proposed header. |
| Allow an upper bound equal to the extent | Read element `n` of an array of length `n`. | Use a strict upper bound and check the lower bound before any unsigned conversion. |
| Accept a raw operation under any grant | A pointer read inside an `ffi` grant. | Check the exact capability. Nested blocks restore the outer set on exit. |

Run `lake env lean Audit.lean` to inspect the transitive dependencies of the
principal results. The audit allows only Lean's built-in `propext` and
`Quot.sound`. The project treats Lean warnings as errors.
[Examples.lean](../formal/Strict/Examples.lean) also checks malformed accesses,
multi-root isolation, release, resource leaks, task conflicts and loop closure.

## Moving through names and standard containers

The [hosted call checker](../sdk/gcc/cxc-safety-calls.inc) uses resolved
parameters to distinguish a consuming move from an observation, a copy,
a scalar transfer and a trivial transfer. [`std::move` and `std::forward`](https://eel.is/c++draft/forward)
are casts. For example, [vector insertion](https://eel.is/c++draft/vector.modifiers)
has separate rvalue and copying overloads. In a positioned insertion the
first explicit parameter is the position and the next one is the payload.
The single-value classification covers vector, deque, list and forward_list.
The model takes the resolved overload as evidence. It does not prove overload
resolution or arbitrary behavior inside an allocator.

```cpp
#include <string>
#include <utility>

bool saved(bool choose) {
    std::string a = "a", b = "b";
    std::string out = std::move(choose ? a : b);
    return a.empty();
}
```

CXC Strict diagnoses `CX2002` because the first object may have been
consumed. The checker forks only the consuming effect. It evaluates the
argument once and reuses declared or inferred return origins for helpers
that return a reference. The [flow step](../sdk/gcc/cxc-safety-flow.inc)
marks every possible same-type underlying owner as consumed when moving
through a reference. A full assignment through the same unique reference
restores the owner. Restoring only one of several possible owners proves
nothing about the others.

The analysis conservatively tracks whole roots. Moving one member or vector
element can also prevent access to a different part of that root. A forwarded
argument to a multi-argument constructor can be treated as possibly consumed
when the final constructor's effects are unknown. These cases need projection
identities and richer constructor summaries for greater precision.

## Range-based loops

A [range-based loop](https://eel.is/c++draft/stmt.ranged) tests its
hidden cursor against an end value before it dereferences the cursor and
later advances it. For example, this function needs no raw-pointer grant
in Strict or Verified mode.

```cpp
#include <initializer_list>

int count_true() {
    int count = 0;
    for (bool flag : {false, true})
        if (flag) ++count;
    return count;
}
```

The [operation checker](../sdk/gcc/cxc-safety-ops.inc) recognizes the
actual artificial begin declaration of the active GCC loop. It checks the
scope and function of all three generated declarations, the immediately
nested block, matching pointer types and element type. Its exception covers
only the generated `*begin` and `++begin`. The source must be a fixed-bound
built-in array or an SDK instantiation of
[`std::initializer_list`](https://eel.is/c++draft/support.initlist.access) or
[`std::array`](https://eel.is/c++draft/array.overview) with pointer iterators.
The latter's iterator type is implementation-defined.

No capability is added to the surrounding scope. Explicit operations such
as `*p` in a loop over a list of pointers, `++p` in the same macro expansion,
or `*a.begin()` on a standard array retain their own checks. Portable mode
still diagnoses the signed increment of `count` above with `CX3008`. A
custom raw-pointer range keeps both `CX1003` and `CX1004` because the
checker lacks an endpoint guarantee. This is a conservative policy decision.

[Range.lean](../formal/Strict/Range.lean) models those observations separately
from the execution of the traversal. `complete` proves that a full traversal
can perform the generated reads and advances and has exactly the prescribed
number of reads, including zero for an empty range. It assumes a valid
range at entry, a common live sequence for nonempty ranges, the specified
library endpoints and a body that preserves cursor validity and completes
each iteration. It does not prove that a reference or initializer list
has live backing storage, that its elements are initialized, or that arbitrary
user code preserves those properties. The GCC evidence extraction and SDK
headers are trusted inputs to this model.

`weak_counterexample` shows why recognizing a generated begin declaration
alone is insufficient. A custom range can report different endpoints when
there are zero live elements. The first read then has no legal step.
`Explore.lean` enumerates 768 combinations of five evidence checks, four
origins and six operators. The corrected rule approves six combinations.
Omitting the source guard admits two further operations on custom ranges.

The model-only command above runs the enumeration and proof audit. Run the
compiler regressions separately to check the exact diagnostic and grant
sets for the generated and handwritten operations.

```sh
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 29 \
    --filter 'range cursor' --json /tmp/range-tests.json
```

## Calls, discriminants and destruction

A check on one optional or expected object cannot authorize another
object's access. A call can change the checked object through a reference
held inside its receiver, even if the member function itself is `const`.
The following return has a stale presence check.

```cpp
#include <optional>

struct Reset {
    std::optional<int>& slot;
    ~Reset() { slot.reset(); }
};

int read(std::optional<int>& slot) {
    if (!slot) return 0;
    try {
        Reset guard{slot};
        throw 1;
    } catch (...) {
        return *slot;  // CX2005
    }
}
```

[Stack unwinding](https://eel.is/c++draft/except.ctor) destroys the
constructed guard before entering the handler. A return by value that
evaluates `*slot` **inside** the guarded scope can still succeed. The
[graph builder](../sdk/gcc/cxc-safety-visit.inc) follows GCC's cleanup
scopes, including [jumps out of blocks](https://eel.is/c++draft/stmt.jump),
and defers temporary cleanup until the full expression ends. It separates
normal, exceptional, break, continue and return edges. An inner catch that
leaves the guard alive does not run its destructor. A potentially throwing
destructor on an ordinary exit also contributes to the exceptional route.
A failed [optional emplacement](https://eel.is/c++draft/optional.assign)
can destroy the previous value without constructing its replacement.

The [call analysis](../sdk/gcc/cxc-safety-effects.inc) uses selected
declarations, formal reference types and possible borrow origins. It drops
facts and invalidates dependent borrows when selected standard owners can
be replaced, including through project reference members and
`std::reference_wrapper`. A mutable argument of type `int&` bound to a
vector element does not on its own resize the vector. The element access
still requires its own checks. A small whitelist of typed expression forms
can establish that a visible nonvirtual body merely inspects its inputs.
An opaque call receiving a mutable owner remains conservative.

Presence evidence distinguishes named objects, direct fields, nested
payloads, literal indices and selected stable integer indices. Assignment,
unknown effects and index mutation invalidate dependent evidence. Only a
checked reference forwarding body can establish the identity of a returned
argument. A return-origin annotation alone describes possible sources.
Opaque selectors, unstable expressions, constant-folded library constructors
and unrecognized observer bodies may require a fresh explicit check.

[Effects.lean](../formal/Strict/Effects.lean) gives independent execution
rules and an executable path analysis for finite compositions of calls,
scopes, branches, abrupt exits and handlers. `authorized` proves that an
approved tag or generation test holds on **every** execution reaching the
requested exit. `join_valid` checks intersection of facts at a join.
`cleanup_counterexample` witnesses the stale lease admitted by skipping
cleanup on a throw. The bounded exploration checks 80 combinations and
finds 20 that would preserve stale facts under a fallthrough-only rule.

The proof assumes canonical slot identities, a write set covering every
effect on each path and a generation change on every invalidation. A lease
generation cannot be recycled while the lease survives. The compiler uses
invalidation events instead of runtime generation counters. The proof does
not certify GCC's extraction of those inputs, hidden aliases across foreign
code, arbitrary constructor or destructor effects, nonlocal jumps or
concurrency. No runtime metadata, new C++ grammar or ABI change is involved.

```sh
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 29 \
    --filter 'effects ' --json /tmp/effect-tests.json
python3 sdk/tests/cpp2_policy.py --cxc "$CXC_HOME/bin/cxc" --std 29 \
    --work /tmp/cpp2-policy --include "$CPP2_INCLUDE"
```

## Static storage and reassigning views

The [C++ draft storage contract](https://eel.is/c++draft/meta.define.static)
applies to the result of `std::define_static_array`, `std::define_static_string`
and `std::define_static_object`. CXC recognizes the SDK's immediate function
template instantiation in `std` with the expected parameter and result shape.
It stops tracing the result back to the input storage. A local vector can
therefore supply reflected annotations. The normal frontend still checks
constant evaluation and Strict still checks the input expressions and later
pointer accesses. Project functions with similar names and other immediate
functions keep their ordinary borrow rules. This relies on trusted SDK
headers and on the C++ constant evaluator rejecting an invalid promoted value.

A view assignment such as `v = v.substr(1)` needs the old origins of `v`
until the right side has been evaluated. In backward liveness, CXC retains
them across an assignment with one immediate binding successor for the
same slot when that binding reads the slot. A binding to an unrelated
view replaces the previous origins. When GCC initializes a borrowed field
separately from a constant aggregate prefix, the field contributes its
origins to the containing local. A captureless lambda with an implicit
object parameter has no capture storage to borrow. Its explicit arguments
still contribute their origins. Capturing closures and explicit object
parameters retain the conservative call rule.

[Storage.lean](../formal/Strict/Storage.lean) separates the concrete
`Eval` relation, including its access trace, from an executable union of
possible origins. The `safe_return` theorem covers arbitrarily nested
rebindings, projections, branches and promotions of one view slot.
Every value selected by an accepted execution points into static or
caller storage, and every access in the trace has a matching grant.
This assumes correct root classification, a complete list of possible
origins and validity up to the return edge. It models a single projected
borrow at a time. The effects proof treats earlier invalidation separately.

The witness `split_escape` projects a local borrow omitted by a rule
that only records the first initialized field. Bounded enumeration finds
four such false approvals among 16 ordered pairs of storage classes.
Skipping the full input of a promotion loses an access check in four
of eight inputs. [StorageCases.lean](../formal/StorageCases.lean)
renders 33 extra C++23 tests and their Lean terms from common typed
examples. Add `--storage` to the proof runner to include these after
the 95 standalone query replays. Storage terms use their own interpreter
and are recorded for inspection outside the query wire format.

The regression suite uses C++26 and later for the reflection library tests.
It also checks the view and closure rules under C++23. The implementation
does not add any runtime checks or change the ABI.

```sh
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 26 \
    --filter 'static promotion ' --json /tmp/promotion-tests.json
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 23 \
    --filter 'rebinding ' --json /tmp/rebinding-tests.json
```

## Task arguments and erased callbacks

The C++ rules for [thread construction](https://eel.is/c++draft/thread.thread.constr),
[joining threads](https://eel.is/c++draft/thread.jthread.cons) and
[async](https://eel.is/c++draft/futures.async) use decayed argument types.
The checker examines the resolved task arguments. A scalar reference
copied into a task contributes no loan. An address expression can transfer
a data pointer directly, and a local array can decay to a pointer.
Function pointers, literal strings and recognized null arguments have
no such storage obligation. The transfer check includes reference wrappers,
view elements, visible fields, captured closures and the template arguments
of selected standard containers and smart pointers. A comparator or
deleter can itself borrow. A visited-type set handles recursive element
types and exhausted traversal budgets cause conservative rejection.

A [C++26 function reference](https://eel.is/c++draft/func.wrap.ref.ctor)
can store a function pointer or bind an object. In the latter case the
object's own lifetime remains relevant even when every field borrows
longer-lived storage. A two-argument constant-wrapper constructor binds
its second argument. A free function pointer or a constant wrapper alone
adds no object loan. `Storage.binding_lifetime` proves that both the
target storage and its projected fields must qualify for return.
`Storage.local_target` witnesses an expired target with a caller-owned
field. Transfers of these non-owning wrappers remain conservative.

A [copied function wrapper](https://eel.is/c++draft/func.wrap.func.con)
can still refer to the original captured object. CXC tracks the deepest
possible borrowed scope through local erased callbacks and by-value
closure fields. It resolves a copy at its initialization point. A separate
field initialization augments the same closure. At a branch, either source
can reach the continuation. Resetting a source after making a copy cannot
discharge the copy's obligation. For a plain list of local reference
captures, the checker uses the depths of the declarations, so a closure
created in a branch can be stored alongside its captured variables.
Mixed or computed captures can require a conservative lexical bound.

[Transport.lean](../formal/Strict/Transport.lean) models a concrete list
of borrowed scope depths per slot and an independent upper bound with zero
reserved for an empty list. `captures` relates concrete payloads to their
summaries. `sound` propagates that relation across assignment, attachment,
branching and sequencing. `authorized` proves that each checked destination
meets its lifetime rule. An ungranted task transfer or a return requires an
empty captured list. A concurrency grant applies only to the task destination.
`cleared_source` shows the original can be empty while its copy keeps a loan.
Enumerating 128 combinations of two input depths, replacement and update
kind finds 27 false approvals and 15 false rejections under late source lookup.

The theorem assumes correctly classified payloads, complete copies,
canonical slots, a nested lexical scope stack and valid input loans.
Its result concerns storage obligations. It does not establish complete
Send or Sync traits, synchronization of a mutable shared pointee, effects
of arbitrary library code, indirect aliases, cross-function callback
summaries or data-race freedom. The compiler conservatively checks
`std::async` even if execution could be deferred. The separate
[parallel model](../formal/Strict/Parallel.lean) requires explicit access
summaries to show the absence of overlapping writes.

[TransportCases.lean](../formal/TransportCases.lean) generates 24 typed
C++23 cases from the original callback, its replacement and the destination.
Run the following commands to compare Lean, an ISO compiler and CXC, then
exercise the larger SDK suite including C++26 function wrappers.

```sh
python3 sdk/tests/proof/run.py --cxc "$CXC_HOME/bin/cxc" --iso-cxx g++ \
    --storage --transport --json /tmp/strict-transfers.json
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 29 \
    --filter 'thread payload ' --json /tmp/task-payloads.json
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 26 \
    --filter 'callable view ' --json /tmp/callable-views.json
```

## Constant addresses and runtime null checks

A strict hosted build keeps GCC's
[null pointer check deletion](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html#index-fdelete-null-pointer-checks)
disabled. GCC 17 also uses this optimizer setting to fold comparisons in
the C++ constant evaluator. That can reject `static_assert(&work != nullptr)`
and the equivalent check inside `std::function_ref` for a constant target.

[Patch 12](../sdk/patches/12-gcc17-constexpr-address.patch) handles
[pointer equality](https://eel.is/c++draft/expr.eq) after the C++ evaluator
has processed both operands. It requires the CXC safety policy, hosted
execution, null check deletion disabled and a
[manifestly constant-evaluated](https://eel.is/c++draft/expr.const) context.
For a null pointer and a direct function or object address in either order,
the symbol table must confirm a nonzero address under the hosted ABI. This
includes compiler-generated inline COMDAT definitions. GCC can represent a
member function or promoted array address with a single same-mode pointer
conversion. Explicit weak declarations, weak references and reinterpretation
are excluded. All other cases fall through to GCC. The patch leaves compiler
flags unchanged and retains the lifetime check on a bound local object.

[Address.lean](../formal/Strict/Address.lean) represents an absent weak
symbol as a null value and a failed evaluation as a separate outcome.
`sound` proves that every additional fold agrees with either link outcome
for every modeled world. `fallback` and `failed_operand` preserve delegation
to the original evaluator outside the policy and on invalid inputs.
`weak_counterexample` rules out a single answer for a weak symbol under
both possible links. The explorer tries both operators on all pairs of
five operand kinds under 16 combinations of flags. The guarded rule folds
four of 800 comparisons. Assuming weak targets are always present gives
four wrong answers. Classifying the compiler's typed operands, checking
conversions and implementing the hosted ABI remain assumptions.

[AddressCases.lean](../formal/AddressCases.lean) generates 20 C++23
probes covering both operand orders and both equality operators. A dependent
`requires` expression first checks eligibility as a Boolean template
argument. The program then checks the comparison's value or observes
substitution failure. Calls to a runtime function and evaluations that
execute a throw supply the eight negative probes. All 20 translation units
are valid C++ and should compile with both frontends. The runner records
the modeled comparison separately from translation-unit acceptance.

```sh
python3 sdk/tests/proof/run.py --cxc "$CXC_HOME/bin/cxc" --iso-cxx g++ \
    --address --json /tmp/address-probes.json
```

Run the focused suite against a matching pre-patch SDK to compare generated
runtime assembly at two optimization levels and diagnostics outside the
policy. Omit `--baseline` to run only the individual compile and execution
checks. Unresolved ELF weak references are tested on Linux.

```sh
python3 sdk/tests/constexpr_address.py --cxc "$CXC_HOME/bin/cxc" \
  --baseline "$OLD_CXC_HOME/bin/cxc" --json /tmp/constexpr-address.json
```

## Reference optionals and replacement

A C++26 `std::optional<T&>` stores a binding. [P2988R12](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2988r12.pdf)
describes the specialization. Its [assignment](https://eel.is/c++draft/optional.ref.assign),
[modifiers](https://eel.is/c++draft/optional.ref.mod) and
[swap](https://eel.is/c++draft/optional.ref.swap) can change the selected
object without writing to the previous one. For example, consider this
valid translation unit.

```cpp
#include <optional>
std::optional<int&> select(int& input) {
    int local = 1;
    std::optional<int&> binding(input);
    auto saved = binding;
    binding.emplace(local);
    return binding;
}
```

The return would leave a dangling binding. Strict rejects it with
`CX2004`. Returning `saved` instead preserves the caller's object.
Changing the constructor to use `local` and the replacement to use `input`
makes the final binding safe to return. Checking only the constructor
both misses an escape and rejects a safe replacement.

[Strict.OptionalRef](../formal/Strict/OptionalRef.lean) defines a concrete
relation `Run` on optional object identities and an abstract interpreter
whose entries list possible lifetimes or emptiness. Depth zero means
storage eligible to escape to the caller. The model assumes nested
lifetimes, live incoming targets and a covering input summary. `sound`
proves coverage after each finite program, including branch joins and
simultaneous swaps with either argument order or self-aliasing. `lifetime`
bounds the depth of any stored target. `engaged` excludes an empty result
after a successful presence check. `exchange_snapshot` requires a fresh
result slot so [std::exchange](https://eel.is/c++draft/utility.exchange)
can retain the old value. `stale_origin` exhibits the escaping local above.
`Explore.lean` compares retaining the old source against 144 combinations
of inputs and actions. Those counts describe the simplified candidate
rule, separate from the compiler tests below.

For a record with several reference optionals, the lifetime summary
may group its fields under one owner. A proof that `h.a` now refers
to the caller says nothing about a local still bound to `h.b`.
`update_covers` allows replacement only for an independent slot and
includes the old origins on a field write. `swap_groups_covers`
uses both incoming summaries, including the case where the operands
belong to the same owner. `forgotten_sibling` shows why a full replacement
can admit a dangling field. Engagement can still use separate field
identities. A swap with unresolved field state drops the corresponding
presence witnesses.

The frontend must identify a real reference specialization, canonicalize
aliases and lower the operation to the right slots. CXC follows direct
bindings and direct local reference aliases. `reset()` and assignment from
`std::nullopt` clear the slot. Rebinding preserves independent copies
and pointers obtained earlier. A reference to a view or pointer also
requires the view or pointer object itself to remain alive. The checks
for owner mutation apply independently. Aggregate updates may retain
prior sources from sibling fields. Unknown aliases and customized calls
can cause conservative diagnostics. In particular the modeled
`std::ranges::swap` path requires arithmetic referents because argument
dependent lookup can select a user swap. Successful conversions appear
as writes. A failure that preserves the old binding needs a separate
unchanged path. The proof assumes those lowering obligations and does
not establish arbitrary alias resolution, exception effects or the
correctness of GCC's trees.

An update can occur inside an ordinary function.

```cpp
#include <optional>
using R = std::optional<int&>;
void put(R& out, int& source) { out.emplace(source); }

R select(int& input) {
    int temporary = 1;
    R result(input);
    put(result, temporary);
    return result;
}
```

The caller sees a completed write after the arguments have been
evaluated. The old source alone would wrongly validate this return.
CXC stores a parameter-to-parameter summary for an already checked,
nonvirtual definition consisting of one direct write to a mutable
reference parameter. The supported bodies rebind through `emplace` or
an assignment from a reference parameter, copy a reference optional,
or clear it through `reset` or `std::nullopt`. Reversing the parameter
order preserves their distinct roles. A temporary passed through a
reference parameter cannot back the resulting binding.

For a conditional or opaque write, the summary conservatively includes
the old binding and eligible borrowed inputs. A scalar parameter passed
by value cannot supply a long-lived referent. The verifier separately
checks conflicting mutable access and drops the prior presence proof.
A computed output without an identifiable slot can trigger `CX2011`.
These checks assume callers supply live inputs and callees respect
their borrow contracts. Storage reachable only through unmodeled globals,
opaque pointers or arbitrary external code is outside the proof.
An unknown call can be rejected even when one particular implementation
would safely clear the binding.

`Call` describes possible results of a completed write. `call_covers`
proves coverage for the selected input, clearing, and conditional
writes to either a whole slot or a field. The input summary must cover
every actual source that can be retained. `unknown_call_needs_both`
checks the two counterexamples to keeping only the old or only the
incoming input. Establishing that an analyzed body has the claimed
effect is a frontend obligation.

The wrapper and the object it references have separate state. For
example, after `R r(n); unknown(r);` the object `n` can remain live
even if `unknown` cleared `r`. `stale_presence` constructs such a
transition with no new borrowed arguments. `call_engaged` justifies
an unguarded read only for an all-present summary. A fresh `if (r)`
retains the actual referent on its true edge by `onPresence_covers`.
The CXC cases also check the exception handler after an opaque call.

The optional proof switch adds 58 generated C++26 translation units. Use
an independent compiler and standard library that implement `optional<T&>`.
The C++29 safety group additionally tests `map::lookup` and `get_ptr`.
The versioned [SDK probes](../sdk/PROFILE.md) test the standard library
interfaces separately from Strict's lifetime policy.

```sh
python3 sdk/tests/proof/run.py --cxc "$CXC_HOME/bin/cxc" --iso-cxx g++ \
    --optional-ref --json /tmp/optional-ref-proof.json
python3 sdk/tests/safety.py --cxc "$CXC_HOME/bin/cxc" --cpp 29 \
    --filter 'optional reference ' --json /tmp/optional-ref-safety.json
```

## Keep the diagnostic categories distinct

* **Undefined when evaluated** includes a read through a built-in subscript
  one past the end, a zero integer divisor, an unrepresentable signed quotient
  and a negative or too-large shift count. See [subscripting](https://eel.is/c++draft/expr.sub),
  [indirection](https://eel.is/c++draft/expr.unary.op),
  [division](https://eel.is/c++draft/expr.mul) and
  [shifts](https://eel.is/c++draft/expr.shift).
* **A possible violation** includes conditional initialization, a range that
  includes an invalid index, or a borrow across a call that might invalidate
  its storage. The frontend can reject or require a checked operation when it
  lacks sufficient evidence. A rejection alone does not prove a bad execution.
* **Additional policy** includes overlapping mutable borrows without an actual
  conflicting C++ access, observing a moved-from string with `empty()`, an
  implicit conversion from an unrestricted `int` to `unsigned char`, and a
  missed application-level close. A [moved-from library object](https://eel.is/c++draft/lib.types.movedfrom)
  can remain valid and [integral conversion](https://eel.is/c++draft/conv.integral)
  can have defined, lossy semantics. These diagnostics enforce a stronger
  contract. A grant is an audit boundary and cannot make undefined C++ valid.

## Frontend obligations

1. Consume resolved declarations and typed conversions after instantiation.
   Use the target layout. Distinguish a selected move constructor or
   consuming call from a cast, a copy and a non-consuming reference binding.
2. Track canonical storage and all possible origins through aliases, views,
   aggregate fields and returned borrows. Compute last reachable use backward.
   Include destructors, exceptional exits and loop back edges before ending a loan.
3. In a compact implementation intersect definite facts and union possible
   origins and invalidations at joins. Invalidate bounds on mutation of the
   index, receiver or a possible alias. Treat unknown effects conservatively.
4. Apply lexical grants to their exact categories. Keep dataflow checks
   active inside grants and check calls into separately compiled code under
   an explicit contract. Lower hidden effects before certifying a summary.
5. Preserve the compiler's single typed pipeline. Use JSON only for testing.
   [The compiler architecture](../spec.md) rules out reparsing source or
   diagnostic output to recover semantic facts.

The proof does not cover arbitrary C++ aliasing, complete lifetime inference,
unmodeled exceptional exits, dependency contracts, ABI lowering, optimizations,
generated machine code or the implementations of foreign operations.
