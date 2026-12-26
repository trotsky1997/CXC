# S40 actual first Native SDK dependency

The complete first source gate was blocked, not accepted. Only the
first required entry was attempted. The actual original source
dev/cxc.cpp includes dev/cxc_platform.h, whose first missing genuine
header was cerrno. The actual selected minimal SDK cannot supply that
header. The next required work is a real, independently selected
freestanding errno dependency, not a claim that the complete compiler
or C++ standard library is now self-hosted.

Reuse the genuine authored cxlib errno interface and existing
sdk/runtime/errno.cpp implementation. The shared cx/cerrno.hpp
contains the original full errno macro body, while the existing
hosted cxlib/cerrno keeps its existing include_next route only in
its hosted branch. The new Native-only cerrno wrapper includes the
shared implementation unconditionally, never include_next.
The explicit freestanding-errno component installs exactly those
three real headers, with a distinct optional include path, and an
actual CXC ordinary Native-compiled errno.obj archive. Its closure
has one four-byte TLS slot with exactly one local TLS identity and
three real global C function exports, validated at discovery. The
existing other optional runtime archives continue to reject TLS.
No hosted SDK, foreign compiler, archive substitution or default
implicit include path is admitted.

The selected compile/link requires explicit -ffreestanding and
--sdk-component=freestanding-errno, on the current Linux x64 CPU
installed SDK. Actual initial-thread TLS startup and selected archive
proof are reported. Ordinary tests check actual errno value storage
and real OS error conversion; Strict rejects the currently unproved
TLS/error-pointer access. No invented interprocedural TLS or
pointer proof, no claim of general thread safety.

The earlier full source gate remains blocked. Lane2's genuine
descriptor boundary and this selected errno component are necessary
but insufficient prerequisites: cstdio, cstdlib, iostream,
string, vector and their underlying C++ template headers and
dependencies remain, and the actual complete compiler requires
raw pointer/lifetime/heap/atomic/exception proofs and full
cross-TU closure. In particular the authored cx/vector.hpp depends on
compare, initializer_list, iterator, limits and utility headers
not present in the current Native SDK and uses real pointer
observers and atomic operations; its header is not a substitute
for the whole dependency closure. Do not turn missing dependencies
into empty declarations or trust unknown bodies.

Future implementation within this stage must prove genuine TLS
identity: actual typed thread-local entity mapped to its physical TLS
region and initialized per-thread storage, reject nonlocal alias escape,
establish a sound cross-TU read/write ownership/effect summary and
only admit a bounded actual verified runtime/call region. A scalar
initial-thread data proof cannot imply arbitrary concurrent TLS or
unsafe raw pointers. The actual current proof remains fail-closed
until implemented and validated; no general Strict claim.

Actual focused observations pending the joint candidate.

## Actual focused candidate observations

The restored compatible S39 objects underwent six affected C++
compilations and one link in 11.454081079 s. Pure explicit component
unit passed 44.595345 ms. The first actual installer failed in
169.359346 ms because the existing C++ compiler refused the
-freestanding environmental selection ("a freestanding environment is
supported only for C input"). This real failure exposed a missing
language-environment prerequisite rather than an archive or header
fixture issue. The narrow actual correction gives this explicit
selected C++ profile its own environmental field and defines the
actual __STDC_HOSTED__=0 through the preprocessor's existing authoritative
predefines, independently of the hosted parser extension machinery.
Other C++ freestanding requests remain rejected; the genuine errno.cpp
runtime producer needs no freestanding conditional and uses explicit
Native compilation without standard include directories. The actual
affected 38 C++ compilations plus link took 31.592837637 s.

Actual selected install succeeded in 80.673174 ms. Three genuine
headers total 4062 bytes; actual errno.cpp compiled in 6.287738 ms to
1928-byte ELF object, 2128-byte archive with one actual member.
Actual independent component gate 10/10 in 75.414809 ms. Unselected
discovery had zero optional work. Explicit discovery read/validated the
actual archive and inspected exact header extents. Ordinary source
459 bytes consumed those three real header images (77, 2726, 1259 bytes)
with actual __STDC_HOSTED__=0; actual compile 7.382682 ms produced
1080-byte object. Internal link 3.318289 ms validated three objects and
two SDK archives, three decoded archive members and one selected
errno member, 24 relocations and initial-thread TLS startup true.
Actual runtime TLS template file bytes0, padded memory bytes8, block
24, actual TLS relocation1; physical executable4096 bytes, actual run
0.324866 ms returned42. Real errno mutation/readback, same slot identity
and OS mapping were exercised.

Explicit hosted selection and default unselected header rejected with
no object. Actual Strict rejection preserved exact CXN0001 declaration
outside native scalar scope at installed cx/errno.hpp:5:1, and CX1003
raw pointer dereference at original source 2:19, no object. Actual isolated
mutation of the one TLS section's size 4 to 8 remained ignored by default
core-only discovery and was rejected by selected discovery (rc2).
No other runtime profile TLS policy was widened. This is prerequisite
work only; the full Native Strict CXC source and two-generation gate
remain uncompleted.

## Additional actual WSLc selected component and required-source retry

The current actual corrected CXC SDK producer was reconstructed from the exact previous binary with standard zstd delta (38,443,648 to 38,458,928 bytes). Fresh independent freestanding-errno installed 38,478,532 bytes, three selected headers 4,062 bytes total, one actual 1,928-byte object and 2,128-byte one-member archive, actual Native compile 6.262191 ms. The WSLc exact CLI progressed through both actual inspections, ordinary selected compile/internal TLS link/execute42, unselected/hosted/Strict refusals, then hit fixture EXDEV on hard-link copy between internal Linux SDK and mounted Windows receipt folder. Raw eight actual action stdout/stderr retained; the original successful Cloud complete 10-case receipt remains separate. No WSLc positive compile or target repeated. The corrected runner's task-owned temporary sibling uses the actual SDK filesystem while preserving durable raw receipts. Its explicit remaining-only path consumed saved selected discovery, executed exactly the two missing changed archive inspections (unselected accepted, selected rejected), checked original actual archive bytes unchanged, and returned PASS0 in 0.109252336 s. No validation limits were relaxed for the malformed archive.

The affected actual first CXC self-source retry on this selected installed profile still blocked: complete real Make inventory709, one actual required `dev/cxc.cpp` compile attempted / zero accepted / 708 deferred, no link or produced generation. Actual current Linux descriptor source branch and selected errno SDK pass the earlier <cerrno> boundary; the next physical error is `dev/cxc_platform.h:8:2 include file not found`, exact written <cstdio>. Real compile 713.680005 ms, whole fail-fast gate 2.440865514 s, rc1. This is evidence of the next unresolved production prerequisite, not a completed bootstrap.
