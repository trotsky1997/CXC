# S40 actual Native stdexcept message ownership and typed EH

Actual required `dev/src/sema/constant_floating.cpp` first rejected
at `semantic_graph.h:4:2` missing <stdexcept> on the exact current
selected-runtime compiler (830.346247 ms, no object/link/target).
Actual non-test compiler source uses runtime_error (59 lexical
occurrences), logic_error (5), invalid_argument (13), length_error
(10); its semantic/parser/diagnostic exceptions derive from these.
Existing cx/stdexcept.hpp depends on general shared_ptr and the old
generic string, not the verified selected Native closure. No reuse of
a hosted wrapper or incomplete shared_ptr.

Finite actual selected source `sdk/runtime/include/cx/native_stdexcept.hpp`
and `sdk/native-minimal/freestanding-stdexcept/include/stdexcept`
declare exactly those four concrete standard-named runtime-only
classes and real inheritance from the installed exception ABI.
C-string and actual counted selected std::string constructors copy
message bytes including embedded NUL and append a NUL. Existing
actual runtime ABI and selected ordinary array allocation are reused;
one checked byte-array allocation contains aligned placement-constructed
immutable control and separate message bytes. Its length calculation
reserves provider overhead/control/NUL before adding. Impossible extent
or actual allocation failure yields genuine typed bad_alloc, not the
default unselected trap allocator. The C-string caller must supply a
valid readable NUL-terminated string; counted input must be live/readable.
No arbitrary pointer-safety or Strict claim.

Message copy and assignment are nonallocating/noexcept, sharing exact
immutable bytes through the already directly verified actual aligned
LP64 strong_count kernel (acquire CAS retain, acq_rel atomic release,
last owner releases once). Assignment retains the replacement before
releasing the previous control; self/same-block assignment is inert.
A saturated/zero invariant is fail closed, never a pretend successful
retain. Final release destroys the actual control and deletes the exact
array allocation. Distinct-owner multi-thread application scope is not
claimed here; public shared_ptr/thread runtime remain separate. Four
actual classes have single out-of-line provider definitions and key
destructors/what; existing exception/bad_alloc ABI ownership unchanged.

C++ references: https://eel.is/c++draft/std.exceptions (C++23 runtime
scope; no future constexpr constructor promise). Actual source and
instrumentation: provider object real physical lock cmpxchg/xadd,
actual typed RTTI/array allocation/deallocation/EH symbols, separate
consumer and thrower TU (including same semantic derived shape as
compiler). Unit verifies counted/copy lifetime, independent original
text, exact no-throw copy/assignment traits, typed catches and
deterministic extent refusal. Separate owner-only actual executable
tests two allocations and real physical mmap/munmap conservation with
copy/assignment no further allocation. Unsupported extra class and
Strict refusal do not publish objects. Existing selected SDK dependencies
must be the actual installed ones, only two new source-owned include
files are explicitly overlaid for this direct gate. Full selected
packaging only after actual physical proof. Actual current direct
verification pending, no selfhost generation or full standard claim.

Actual first direct gate passed all 12 recorded observations on the
existing selected combined runtime, including two read-only physical
inventories, four real compilation actions, two internal links, two
real targets, and two expected rejection actions. Outer elapsed
1.840593569 s; no producer rebuild. The real provider compiled in
0.071258388 s to 46112 bytes; thrower 18600 bytes / 0.086587961 s,
consumer 34288 / 0.079918328 s, owner 13296 / 0.067581152 s.
Actual typed link ran in 0.316723645 s, validated 11 objects / 1590
relocations / 36864-byte executable; typed target returned 42 in
0.006488442 s. Actual owner link 0.240371623 s validated 10 objects /
1045 relocations / 28672-byte image, and target42 in 0.018150409 s.
Each link has 2 EH and 1 RTTI runtime members and 6 actual selected
archive members. The exact owner trace mapped 61 and 60 bytes, then
unmapped both same addresses and lengths; no unrelated retained arena.
Actual unsupported compile returned 1 in 0.059037390 s, same strict
control 1 in 0.272095963 s, no accepted object. Both actual targets
had zero ambient stdout/stderr.

The exact retained actual provider object and physical readelf ELF
header/sections/symbols/relocations/groups inventory (107474 bytes)
show 56 strong definitions, 56 weak definitions, 21 named imports,
46 COMDAT groups. These are physical evidence for later exact selected
archive admission, not a blanket allowlist or claim of broad standard
exception support. The retained source-only compile command and
machine/symbol raw receipts are preserved; no dependency JSON was
requested by this initial direct provider action. A subsequent scoped
consumer can reuse these exact actual object bytes rather than
recompile merely to reproduce them. Selected installation and actual
original-source frontier remain later gates.
