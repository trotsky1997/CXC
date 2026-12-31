# S40 Native pinned regular read boundary (direct Native measured boundary)

Actual original CXC SDK discovery missing fcntl.h and BMI missing fstream.
No broad POSIX or stream fallback. A single private Linux x64 Native
provider uses existing raw kernel and descriptor-close implementation.
Counted component validation, O_PATH nofollow leaf/directory pin, regular
metadata, verified own-descriptor reopen and dev/inode comparison;
size limit before caller allocation, exact counted reads, a separate EOF
check and driver prefix-only read. Root and actual cwd anchors are explicit.
Running image identity has only its dedicated comparison; no general
stat or writable descriptor API. Move invalidates old owner. Close consumes
each owned descriptor before one kernel close; no retry after close EINTR.
Read/fstat/open preserve interrupted-operation retry. Error codes are raw
Linux negative status, not ambient libc errno.

Direct actual test scope: new provider and test consumer compile with the
same selected compiler/sysroot explicit freestanding profile, retain both
actual physical ELF/dependencies, one internal link and one target42.
Controlled local fixtures assert exact NUL/high bytes, empty, prefix-only,
complete extent and EOF accounting; invalid component, missing, directory,
symlink leaf/intermediate and FIFO refusal; oversize refusal; transfer
ownership; same pinned inode still reads old content after a controlled
test-only original-name replacement; new name sees new inode; truncate
causes short read refusal and growth causes one-byte EOF refusal. Actual
target executable pin and current image dev/inode check. Test-only raw
rename/truncate affect only freshly created fixture paths. No product write
or general raw descriptor access. Observer records real process rc before
assertions, actual object dependencies/symbols/relocations/sections and raw
trace. Optional explicitly authorized strace EINTR injection is labelled
fault instrumentation, not spontaneous kernel evidence.

Actual direct provider/consumer/target passed below. No SDK archive/installer/production discovery
or BMI migration yet. Selected fs paths archive currently has two exact
members; only real physical provider evidence may justify a third exact
member/header/validator delta. Subsequent actual original callsite migration
must preserve path-probe and byte metrics, bounded component validation
and actual consumer error semantics. No hosted fallback or generic
filesystem::status check substitution. Stage-only draft, not admission.

## Actual selected CP159 direct gate

Selected immutable CP159 float-limits SDK, Linux x64 Native CPU,
C++23 freestanding-stdio compile and freestanding-runtime internal
cxclinker. Provider0 0.215854330 s / ELF 9,776 B; consumer0 0.114666905
s / ELF 13,256 B; link0 0.968183545 s / image 16,384 B; controlled
target42 0.032667004 s; observer0. Both actual dependency sidecars accepted
and complete. One exec per action; no exec fallback or connect. Link proof
accepted, 3 objects, 13 archive inputs/29 decoded members, zero selected
archive members, 224 input relocations checked. Provider real ELF has
47 symbol entries (20 global function definitions, 3 weak definitions,
no named undefined symbols), 15 sections, 52 + 3 RELA entries.
Raw target trace contained 43 openat, 41 close, 22 fstat, 2 newfstatat,
14 read, one controlled rename, two controlled truncate, one execve
and target exit42. Not spontaneous EINTR: injection was not enabled.
All controlled assertions passed, including same pinned old inode after
replacement, newly named inode, exact NUL/high bytes, short/growth refusal,
bounded read, empty/EOF, symlink/FIFO/directory refusal and move lifetime.
No actual install/assembly of the new member into a selected SDK yet,
no production discovery/BMI migration, no general POSIX or Strict claim.

Actual raw local `work/cp161-native-pinned-regular-read-direct/receipts`:
provider/consumer objects, dependencies, diagnostics, physical tables,
link facts, target trace, observation, fixture-owned files. The actual
runner recorded contents 0 (2-byte file including newline).
