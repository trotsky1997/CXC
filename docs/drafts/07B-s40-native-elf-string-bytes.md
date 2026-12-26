# S40: explicit actual ELF string-table byte transfer

Coherent CP22 original ELF TU reproduces native_vector.hpp:94:13–25
actual exact-element range assertion, compile3.494803537 s,
no object/link; raw
/evidence/S40/receipts/cxc-distinct-required-tu-g1-cp22-target-output-numeric.
Exact actual source has two concrete heterogeneous range
operations: ObjectFile::strings vector<char> to strtab
OutputSection::built vector<uint8_t>, and names_ vector<char>
to shstrtab built. Diagnostic does not expose T; this is a real
required source conversion and not a claim of sole instantiation
obstacle. Existing vector exact-element copy restriction intact.

Primary C++ draft [conv.integral] https://eel.is/c++draft/conv.integral:
destination unsigned value is congruent modulo its bit width.
Explicit unsigned-char to uint8_t preserves every actual octet
including signed char's high bits and embedded NUL. The source
is a counted owner, not NUL-terminated text. The narrow helper
reserves the full actual destination before clear, so the
existing typed allocator failure leaves prior owner unchanged;
then a one-pass append performs the explicit byte conversion,
no further allocation (capacity sufficient), no default
zero-fill pass, no raw nontrivial lifetime operation or fake
generic vector facade. Actual two writer callsites consume it.

Direct target verifies 256 input/output bytes, exact source
owner address/capacity preserved, existing destination growth,
smaller transfer reuse (NUL/high/ASCII), empty clears size
while retaining capacity, actual work counters 256/4/0,
typed/dependency physical and native internal link/target.
No broad previous vector gate or full Strict product claim.

A distinct actual allocation-failure mode executes the same
produced Native target under a 14 MiB child-only RLIMIT_AS
(util-linux prlimit wrapper, no PID and no parent/host setting
change). The source owner holds exactly 8 MiB, existing
destination three bytes, then the real reserve requests the
same extent and must receive actual kernel ENOMEM; actual
typed std::bad_alloc catch verifies zero copied bytes,
unchanged destination pointer/capacity/size/content and
unchanged source owner and sampled boundary bytes. The trace
must show source allocation success and actual matching
destination extent ENOMEM, then physical owner releases.
The existing genuine Course process-lifetime small EH arena
1 MiB is classified separately (not faked free); no other
retained anonymous mapping. Only actual instrumentation
prlimit and the task-owned target, no new runtime provider
or hidden process. If actual resource semantics differ,
preserve the real attempt before deciding correction.

CP23 focused actual first PASS4/4, outer 2.715630986 s,
observer 2.617844729 s; actual CXC compile 1.419709019 s
and internal cxclinker link 0.969559708 s, ordinary target
rc42 0.031810721 s, separate same target under child-only
limit rc42 0.098166521 s. Four ordinary groups passed;
actual copied counts 256/4/0, four owner mappings and four
releases. Actual object 69,024 B, image 36,864 B, ten link
objects, 22 archive members decoded/seven selected, 1,479
image relocations. Typed facts: 5,722 walked nodes, 381 type
rows, 877 entity rows, 318 direct calls, 18 template
instances and 32 dependencies. Physical dependency work:
129,226 input bytes, 33 identities, 284 probes.

Actual child-only limit 14,680,064 B; actual source payload
8,388,608 B, successful allocation extent 8,388,647 B, equal
destination extent failed with kernel ENOMEM; caught genuine
typed std::bad_alloc. Actual target verified unchanged prior
source and destination, zero copied. Three successful
anonymous mappings, two actual owner releases; the single
remaining 1,048,576 B is the already established process-
lifetime EH arena. Only the actual task child was limited,
no parent or system change. Raw artifacts
/evidence/S40/receipts/elf-string-bytes/observation.json
and action traces. Original product TU remains a separate
gate; no broader Strict bootstrap claim and no repeat.

Matching coherent CP23 original ELF source crossed its prior
finite-vector exact-element assertion, now genuine complete
Strict CXN0001 class/template boundaries: selected
char_traits_core.hpp12:1 and type_traits_core.hpp9:19.
One actual compile 5.452370389 s, no accepted object/link/target.
Raw /evidence/S40/receipts/cxc-distinct-elf-g1-cp23-dump-byte-boundary.
No broad declaration waiver or full Strict bootstrap claim.
