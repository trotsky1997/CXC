# S40 bounded concrete-owned callback prerequisite

The actual vendor nlohmann callback type is an owning std::function
of bool(int depth, parse_event_t event, BasicJsonType& parsed) at
line 12910. Existing freestanding cx/function.hpp depends on
new/heap, missing invocation traits and type-erased dispatch.
Earlier S40 actual ordinary Native gates proved direct variadic
invoke and forwarding, mutable borrowed callable calls and state,
move-only object operations, and real resource lifetime support.
They do not yet supply a general owning allocation/type-erasure
runtime or std::function.

The independent owned_callable_core.hpp contributes one actual
typed inline ownership primitive: explicitly selected non-reference
callable F, at most 64 payload bytes and 16-byte alignment (the
wrapper includes its own activity flag), actual move construction,
deleted copying and assignment; the source becomes inactive on
transfer. F remains responsible for its own valid move/destruction
semantics; a moved-from owner remains destructible, but never
invokes the inactive callback. Checked try_invoke accepts a
caller-owned bool result and direct forwarded arguments and
requires the actual callable return type bool. It returns false
and preserves output when inactive, distinct from a real callable
returning false. The active result is published after the real
callback invocation completes. The wrapper owns the concrete F,
not resources F merely references, and supplies no type erasure,
heap allocation, empty default construction or arbitrary external
execution. This is a deliberately bounded ordinary prerequisite,
not a standard function wrapper or dynamic lifetime proof.

The actual fixture uses one local move-only parser-like callable
bool(int,int,Record&) with owned logical lifetime token and real
move/release/call counters, mutates the real record through the
proved forwarding path, rejects a moved-from owner without
changing result or record, and distinguishes successful false
callback result. The actual exact 64-byte payload boundary is
also invoked. Four compile-time assertions and seven runtime case
groups must report two real owner moves, one owned release and
two actual parser callback calls before executable status 42.
Three independent controls reject oversize, over-aligned and
copying payloads with actual diagnostics/no object; identical
positive source Strict must reject unsupported generic/ownership
proof rather than silently falling back. The actual focused
compiler uses the real selected installed header SDK and actual
new owned source dependencies, no new installed standard-facing
material. Raw native typed/physical compile/link/target and
negative evidence are recorded. Prior functional/hash/header
gates remain untouched; S40 is not complete.

## Actual focused result

The first exact gate passed all seven actual actions (1.843466787 s
outer / 1.762483563 s inner). Ordinary Native compile
(0.330904165 s) produced 13,384 object bytes and actual typed
evidence: nine instantiated entities, 640 walk nodes, 919 type
requests/112 type rows, 201 entity requests/112 entity rows,
96 declarations, 230 expressions, 184 conversions, 14 direct
calls and four dependencies. Physical dependency facts recorded
12,534 input bytes, five identities and four include probes.
The actual internal linker (0.177419715 s) validated two objects,
one core archive (two decoded/zero selected members), 30 sections,
47 symbols and 104 relocations, producing an 8,192-byte image.
The real target returned 42 (0.013571133 s), validating four
compile-time assertions and seven runtime case groups including
two actual owned moves, one owned release, two real parser-callback
invocations, inactive-state conservation, and the exact 64-byte
callable payload boundary.

The original positive source under Strict exited 1
(0.528704788 s), with 64 complete CXN0001 diagnostics, zero omitted
and no object. Actual oversize (0.205846405 s) and overalignment
(0.180465185 s) controls each produced one complete semantic
"static assertion failed" at the real owned_callable_core.hpp
13:5 and 14:5 respectively (written ranges 5–17 inclusive).
Actual deleted-copy control (0.194633171 s) produced a single
complete semantic "use of a deleted function" at its source
9:38, written range 38–42. All three exited 1 without objects.
Each of the seven actions observed one actual execve and no
alternate tool or connect; no action was repeated. This is real
bounded concrete callable ownership only, not general type
erasure, allocation, std::function, or Native Strict product proof.
