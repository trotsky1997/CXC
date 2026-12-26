# S40 actual BMI JSON writer and outer driver output prerequisite

Two actual CXC module BMI JSON writers consumed by outer
cxc.cpp SDK and BMI inspectors and the staged provider facts
in driver/toolchain.cpp previously required std::ostream.
Extract the existing schema/field order and typed record
serialization to native_module_bmi_json.h, using actual
support/byte_output.h and shared quoted_byte_runs.h. No
fake stream API; exact unicode_all control escapes and
raw-high byte preservation (not UTF-8 validity claim).
Counted chunks short-circuit on first sink failure; selected
Native OutputStream and actual Hosted maintenance file sink
share this representation. Staged facts retains real file
close and checks both writer and file status before publication.
Codec and physical BMI read-back remain unchanged, including
filesystem/fstream dependencies not yet Native-admitted.

Direct ordinary Native fixture constructs the actual BMI model
record/container and calls the exact production writer for
inspect/provider/export-array (including empty). Exact
schema/order/line endings/control escapes and raw high bytes,
maximum u32/u64 serialization case, actual read-only task file
failure with sticky status and no modification. These are
writer inputs, not a claim the fixture's synthetic counts
are an accepted decoded module or actual object extent.
Real selected output archive and actual physical object,
internal link, process stdout and syscalls; no host fallback.
Direct gate pending; broader CXC and Strict self-bootstrap
remain blocked.

First actual direct compile rc1 2.022477504 s outer,
main.cpp:11:29 undeclared name (std::move). Actual writer
does not require that name, fixture inserted an owned
record with std::move without explicitly including
<utility>; selected vector intentionally only exposes
its own cx::rt movement helpers, not std::move transitive.
Add actual standard declaration header to the fixture only,
no writer/codec/producer or validation relaxation. First
raw module-bmi-output-source preserved, no object/link/run.

Corrected actual direct compile 2.944422561 s, internal
link 1.841611855 s, target42 .148551266 s, whole initial
corrected observer attempt 5.203214524 s. Actual 80296-byte
ELF object and 45 input identities; 17 linked objects,
1909 relocations, 61600-byte executable; actual output
archive selected1 and EH2. Inspector/provider/export array/
empty array stdout exactly 1331 bytes, stderr0 (including
all old unicode escapes, raw high bytes, maximum u32/u64).
Actual target returned42 and verified both rejected
writes/sticky io_error and close. Trace shows task-owned
read-only.bin real O_RDONLY fd3, actual close(3)=0, zero
write attempts to fd3. Observer originally incorrectly
required an EBADF syscall; real read-only status is rejected
before syscall. Exact assertion replaced with observed open/
close/no-write and sticky target checks, no product changes.
First corrected raw module-bmi-output-source-utility
preserved, replay checks retained output and provenance
without executing compiler/linker/target.

Final raw-only replay PASS .138373204 s, raw
module-bmi-output-source-replay, retained all three original
actual actions; no re-execution. Actual stdout 178 write
calls totaling 1331 bytes, matching exact expectation.
Typed work: 9 template instances, 307 direct calls,
44 dependencies (45 source/input identities).

Matching CP22 actual production writer positive gate 5/5 PASS,
outer .984369999 s, raw module-bmi-output-production; real
current selected compiler staged provider facts and real outer
module inspect agree exactly on four decoded typed export rows,
692-byte physical BMI and 3752-byte provider object. Actual
Strict provider accepted and validated ABI/object; separate
ordinary importer actual 1208-byte object, typedBindings4,
importedCalls4, bodySafety unproved; actual internal link
4096-byte physical executable and target42. No direct helper
or prior negative repeated. Actual action wall durations:
- provider: rc 0, 0.321817250 s.
- inspect: rc 0, 0.026899007 s.
- importer: rc 0, 0.162060736 s.
- link: rc 0, 0.217508368 s.
- target: rc 42, 0.017382833 s.
Real staged facts and outer writer both exercised; no broad
module body or full compiler self-bootstrap claim.
