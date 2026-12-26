# S40 finite copyable enum-event const-callback prerequisite

The real vendor nlohmann parser callback at 12910 is
std::function<bool(int,parse_event_t,BasicJsonType&)>; parse_event_t
is a byte enum class. The parser stores a const nullable callback
(13367), tests occupancy and passes that const callback by value
to the SAX callback parser (12955). The existing proven finite
move-only erased local callback takes int event, has checked
nonconst invocation and does not copy. This new explicit partial
ownership primitive addresses the genuine typed-event and copying
requirements without disguising the old owner as std::function.

The copyable_enum_callback<Event,Context> uses the same already
actually proved bounded 64-byte/16-aligned placement storage.
Event is an enum with actual uint8_t underlying type. Target
admission requires a concrete rvalue, nonthrowing copy/move/
destructor and const exact bool(int,Event,Context&) call.
Four actual typed function thunks perform const dispatch, copy to
vacant physical storage from a const concrete source, destructive
move, and destruction. The copy constructor owns a separate actual
copy of the current target state. Explicit try_copy_from admits
only a vacant destination and actual live different source; it
rejects self/occupied/empty requests without changing either
owner. Move empties the original, destroys the prior lifetime and
publishes the actual new pointer. Default/null are empty, explicit
bool tests occupancy, and checked const invocation preserves
result/context on empty, distinct from a genuine false value.
Copy/move assignment, arbitrary signature, mutable-only target,
potentially throwing copies/calls, heap, type-erased allocation
fallback, and standard std::function's general error contract are
not provided. No std header façade or installed component changes.

The actual fixture uses a true enum-class byte event and real
local const-callable target with independent mutable state. It
tests nullable empty and copy of empty; actual const invocation,
copy construction from const (same starting state but independent
subsequent state), occupied/self copy refusal and empty-source
rollback, valid vacant copy, destructive move and empty-source
invocation, real false decision, explicit reset and actual
automatic owner release. Two compile-time assertions and fifteen
runtime groups verify two real copies, two moves, five total
destructions, three unique releases and five actual const callback
calls through real typed thunks. The actual independent negative
controls admit neither arbitrary int event, potentially throwing
copy, nor nonconst-only target; no objects. Identical positive
source Strict must reject unsupported erased/generic effects. The
actual selected Native SDK, owned source dependencies, true typed
facts and internal link/executable target 42 and raw process
traces are required. Prior move-only erased and typed slot gates
remain unchanged. This is not full vendor parse or a complete
dual Native Strict bootstrap.

## Actual focused result

The first exact seven-action gate passed (2.365669475 s outer /
2.256454019 s inner). Ordinary Native compile (0.428600058 s)
produced 18,728 object bytes and actual typed facts: seven
instantiated entities, 1,248 walk nodes, 1,539 type requests/133
type rows, 371 entity requests/188 entity rows, 171 declarations,
401 expressions, 321 conversions, 26 direct calls and nine
dependencies. Actual typed rows include call_target, copy_target,
move_target and destroy_target. Physical dependency evidence
recorded 26,714 bytes, ten identities and 16 include probes.
Actual internal link (0.167457760 s) validated three objects,
one core archive (two decoded/zero selected), 40 sections,
120 symbols and 264 relocations, producing a 12,288-byte image.
Real target returned 42 (0.017454378 s), validating two
compile-time assertions, fifteen runtime groups, two actual
copies, two moves, five destructions, three unique owner releases
and five actual const calls. The actual enum intrinsics correctly
admitted the byte-typed event. Independent cloned target states
and refusal/empty-result preservation were checked by execution.

The original positive file in Strict exited 1 (0.697102041 s),
64 complete CXN0001 diagnostics, zero omitted, no object.
Actual invalid int event (0.282296773 s) and potentially
throwing copy (0.257949793 s) each returned 1 with one complete
semantic static assertion fail at real copyable_enum_callback.hpp
21:5–17 and 110:9–21 respectively. The actual nonconst-only
target (0.258729529 s) returned 1 with a complete single semantic
"no viable function for the call" at real header 112:40–41
written token. None published an object. Seven observed actions
each executed one real executable, no alternative compiler/linker
or network connect. No completed action was repeated. The
verified bounded copyable typed precursor is not generic
std::function, full standard library, vendor parse or dual
Native Strict self-bootstrap.
