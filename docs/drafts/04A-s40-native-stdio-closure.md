# S40 actual existing freestanding stdio descriptor bridge

The next actual CXC production entry dependency after the prior
<cerrno>/descriptor work is <cstdio>. Actual Capture::file uses
fopen for read, exclusive owned raw fd and fdopen("w+b"), retains
raw fd on failure, fclose cleanup. Actual Redirect uses fileno of
these streams and fflush(nullptr). cxc.cpp read_bytes uses actual
fseek, fread, feof/ferror and fclose; interpreter capture also uses
fflush and read. These are not declarations to stub away.

Existing sdk/runtime/stdio.cpp already implements a real opaque
unbuffered FILE own-handle state, stream lock, allocation, TLS
errno, byte and wide operations. Existing cx_stdio_adopt_native
owns native handle only on successful allocation but does not
check actual OS access-mode compatibility. Its actual Linux
x64 POSIX extension now exposes fdopen and fileno in the genuine
stdio header and implementation, not a parallel fake FILE/stdout
class. Windows/other implementations are not changed. fdopen
validates mode spelling and F_GETFL access, rejects invalid fd,
O_PATH, incompatible access, and malformed mode without consuming
the raw fd. Valid r/w/a optionally +/b. No open, truncation, duplicate
or seek: existing offset preserved. Real allocation occurs before
potential append-mode status mutation; failure releases only the
new FILE storage, never caller fd. Actual O_APPEND kernel status
flag enables append writes even after a seek, preserving other
status bits. fileno returns the actual borrowed descriptor under
existing stream lock; stream remains the owner and fclose closes
it once. No caller reuse of a freed FILE pointer or hostile
concurrent descriptor mutation claim.

The actual closure includes the unchanged genuine host.cpp
allocator, sync.cpp futex, selected freestanding errno runtime,
wide_multibyte.cpp and existing UTF8/UTF32 providers (actual wide
operations reference these). Explicit direct actual Native
ordinary compile of existing stdio.cpp is first; then actual
dependency objects and the task-local unit, all via one selected
CXC and actual freestanding headers, no hosted stdio fallback.
Only successful native link and target42 with actual physical
ABCD file prove the scoped operation witness. If a required source
or native link/target refuses, the actual diagnostic and accepted
prefix are retained, status blocked, and remaining actions not
invented. No partial <cstdio> installation. This is not complete
freestanding cstdio (formatting/temporary/other wrappers have
further actual dependencies), not dynamic Strict proof and not
S40 self-bootstrap. The unit specifically verifies nontruncating
w+b adoption, preserved offset, invalid spelling/access FD
ownership, borrowed fileno identity, actual append after explicit
seek, actual EOF/error/reset and close status.

Primary references [fdopen(3p)](https://man7.org/linux/man-pages/man3/fdopen.3p.html),
[fopen/fdopen(3)](https://man7.org/linux/man-pages/man3/fopen.3.html),
[fileno(3)](https://man7.org/linux/man-pages/man3/fileno.3.html).
Initial actual selected SDK discovery accepted; the first compile
attempt (0.071236504 s) never reached the source because the
fixture supplied a preprocessor definition instead of the required
explicit language option. Actual selected driver refused precisely
"Native freestanding errno component requires explicit C++ -ffreestanding".
The fixture now requests real -ffreestanding on compile and link,
without overriding the compiler's hostedness macro. Preserve this
initial refusal; no source or SDK change. The next actual attempt
must reach the genuine existing source.

Corrected direct exact genuine closure accepted scoped ordinary
Native, outer3.091724223 s / inner2.893959306 s. Real process
audit inspect1, compile7, internal link1, target1 returning42.
All seven actual separately emitted ELF objects: stdio17864 bytes
(compile0.430843 s), host allocator1944 (0.202433 s), sync1072
(0.167925 s), wide_multibyte7624 (0.486900 s), UTF8 3256
(0.184118 s), UTF32 3992 (0.205440 s), actual witness5632
(0.274260 s). No alternate compiler/link invocation. Selected
actual freestanding errno archive decoded1/selected1, minimal
archive decoded2/selected0, internal validated link9 objects,
2 archive inputs/3 decoded/1 selected, 363 relocations,
28800-byte image entry4214784, runtime request/hit/built1/0/1,
no EH/RTTI. Genuine TLS startup memory112 bytes/block128,
TLS relocations8. Link0.532791 s, target0.099446 s. Actual
physical task-local file ABCD, zero ambient output, actual target
predicate proves FD borrowing/ownership, invalid-mode/access
refusal preservation, nontruncating adoption at existing offset,
append after explicit seek, EOF/error/reset, actual closure.
No installed stdio component yet and no Native Strict proof of
this dynamic runtime: these are actual ordinary Native direct
objects and selected errno integration only.

Reproduce:
    python3 dev/tests/native_s40_stdio_closure_cli.py --compiler ACTUAL_FREESTANDING_ERRNO_INSTALLED_CXC --directory ACTUAL_RECEIPTS
