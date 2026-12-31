# S40 bounded aligned placement lifetime prerequisite

Actual earlier concrete owned_callable proved ordinary move/destructor
ownership and real direct invocation, but not type erasure or explicit
placement construction. The existing Native SDK PA32 placement
acceptance fixture uses actual hosted include directories and external
hosted ELF linking; that is not evidence that the currently installed
minimal Native SDK supports independent placement lifetime. Its
ordinary allocation runtime is not installed here. Before attempting
an erased callable, this distinct prerequisite must prove actual
storage lifetime, not cast raw bytes to a live object or copy an
arbitrary object representation.

The owned inline_object_slot.hpp defines a unique internal placement
allocation signature (explicit caller-owned storage address and
matching placement delete), not the ordinary heap operator or a new
std-facing header. Each slot physically owns aligned 64-byte byte
storage, valid object size <=64 and alignment <=16, no default live
value. Nonthrowing construction, move and destruction are explicitly
required; a successful genuine language placement new begins the
actual T lifetime and its exact returned pointer is retained. Checked
emplace rejects occupied storage. Destructive transfer requires a
distinct vacant destination and occupied source, constructs the
destination from the actual move, then explicitly destroys and
vacates the prior object's source. Reset and destructor destroy only
the actually live object; no copying of storage representations,
no union aliasing, no heap, no assumed pointer lifetime after reset.
Slots themselves cannot be copied or moved. Ordinary callers must
respect the lifetime of a borrowed pointer returned by get and
reacquire it after changes.

The actual focused fixture has two type/layout assertions and twelve
runtime check groups: actual empty and live state, exact returned
pointer physical alignment, occupied/self/empty transfer refusal,
real move-only aligned object transfer, explicit destruction,
idempotent reset, reconstruction, read-only observation and automatic
release at scope exit, plus actual 64-byte payload/16 alignment.
It checks real two direct constructions, one move construction,
three destructions and two unique logical resource releases. Separate
actual oversize, over-alignment and potentially throwing move
instantiations must reject; the identical ordinary positive source
under Strict must refuse unsupported generic/raw-storage lifetime
without publishing an object. The gate is actual Native compile with
typed/dependency facts, internal link proof and actual target return
42, on the current selected installed header SDK and own new source
prerequisite only. No host fallback, no installed std header, no
type-erased callback, no full product/bootstrap claim. If actual
Native semantic/lowering support cannot perform this genuine
placement construction or destruction, the exact first compiler
failure is the evidence and an actionable compiler prerequisite,
not a reason to substitute raw copying or a hosted implementation.

## Actual first scoped result

The first exact seven-action gate passed (2.169853245 s outer /
2.088231293 s inner). Ordinary Native compile (0.442266105 s)
emitted 11,424 object bytes and real typed facts: ten instantiated
entities, 800 walk nodes, 1,254 type requests/99 rows, 278 entity
requests/131 rows, 116 declarations, 349 expressions, 285
conversions, 35 direct calls and eight header dependencies.
Physical dependency evidence observed 19,224 bytes, nine identities,
15 include probes. Actual internal link (0.176783827 s) validated
two objects and one SDK archive (two decoded/zero selected
members), 29 sections, 42 symbols and 73 relocations, yielding
an 8,192-byte image. The actual target returned 42 (0.012555984 s)
after two compile-time assertions and twelve runtime groups,
with actual two direct constructions, one move construction,
three destructions and two unique owner releases, including the
64-byte/16-aligned boundary.

The original exact positive file under Strict exited 1
(0.664728689 s), 64 complete CXN0001 diagnostics, zero omitted,
no object. Each actual unsupported control exited 1 with a complete
single semantic static assertion failure/no object: oversize
0.210575784 s at actual header 22:5, over-alignment 0.217467501 s
at 23:5, potentially throwing move 0.212817792 s at 24:5; all
written token ranges 5–17 inclusive. Seven observed actions
each had one actual execve, no alternate tool or connect; no
action was repeated. This proves the finite ordinary placement
lifetime prerequisite, not general erased callable, heap, or
Native Strict product acceptance.

The subsequent authorized erased local callback extracts this same
bounded placement construct/destroy mechanism and type constraints
into a shared internal storage helper used by both owner types.
The typed slot interface, valid-size/alignment/nonthrow constraints,
returned-pointer ownership, occupancy and destructive transfer
contract are retained. The actual earlier receipt above is
preserved; the shared implementation change requires exactly one
affected typed slot gate, along with the new erased owner gate.

### Actual affected shared-helper regression

The single affected shared-helper gate passed all seven actions
(2.404061763 s outer / 2.332908654 s inner). Real compile
0.456510412 s produced 14,776 object bytes, 10 actual template
entities, 835 walk nodes, 1,287 type requests/112 type rows,
287 entity requests/140 entity rows, 125 declarations, 349
expressions, 285 conversions, 35 direct calls and eight dependencies.
Physical source/header facts were 20,178 bytes/nine identities/
15 include probes. Real internal link 0.192490534 s validated
two objects/one SDK archive, 38 sections/52 symbols/87 relocations,
8,192-byte image. Real target returned 42 (0.038349306 s), with
prior two static and twelve runtime groups and identical
construction/move/destruction/release counts and boundary.
Real Strict rejected 64 complete CXN0001 diagnostics (0.743100842 s),
with no object. All three actual unsupported controls rejected
with complete single semantic static assertions at the refactored
type constraints header 27/28/29:5 (written ranges 5–17), no objects.
Each actual action had one observed execve and no alternate tool
or connect. No other prior prerequisite was repeated.
