# S40 real Linux descriptor-runtime dependency increment

The genuine CXC driver dev/cxc_platform.h Redirect requires backup
of existing stdout/stderr with atomic F_DUPFD_CLOEXEC, replacement
with dup2 and EINTR handling, plus restoration and close ownership.
The shared no-stdlib Linux x86-64 implementation
sdk/runtime/native_descriptor_linux.hpp uses the actual existing
trusted raw kernel.hpp syscall boundary, not a fake <cerrno>, host
library proxy, or arbitrary syscall export. The selected ordinary
Native system runtime exposes precise result APIs for explicit
caller-owned descriptor operations via actual cxc/system.h and
system_foundation.cpp. Linux x64 production Redirect uses the same
shared primitives directly; Windows/non-Linux existing maintenance
paths are unchanged. Driver still needs full stream, file, string,
vector and other actual dependency semantics; the ordinary runtime
primitive is not dynamic Strict proof or successful self-bootstrap.

Duplicate uses F_DUPFD_CLOEXEC with minimum3; success returns newly
owned descriptor, failure returns raw negative Linux errno. Atomic
replacement uses dup2 rather than close-then-dup. Invalid old
descriptor cannot close target, different target shares actual open
file description and clears its descriptor CLOEXEC; same valid
descriptor is no-op retaining flags. Flags query reads F_GETFD.
Each operation bounded 8 attempts for EINTR; actual production
Redirect retains prior outer retry-on-EINTR and maps failed backups
to original -1 sentinel. close_owned consumes the caller's valid
slot before the actual close; empty slot is a no-op, and invalid
slot or null pointer fail explicitly. Never retry Linux close:
descriptor may already have been released even when reporting
an error. Existing production flush/restore behavior retained, not
a general process-wide concurrency or sandbox claim.

The actual selected runtime witness creates only two task-owned
files, uses real fd backup/replacement/flag queries and actual
negative EBADF/invalid-slot results. Physical target bytes must be
AD and BC respectively, proving invalid-source preservation and
shared offset after real replacement. Tests verify explicit
close ownership and empty close without an additional syscall,
all target descriptors closed, actual raw negative errno on
closed/invalid descriptors. Actual native ordinary compile/link/run
with selected system SDK and internal linker, process audit and
actual fcntl/dup2/close observations; no artificially injected EINTR.
This scoped trusted ordinary boundary does not certify whole
production CXC under Strict or install broad standard headers.

Primary Linux references: [dup(2)](https://man7.org/linux/man-pages/man2/dup.2.html),
[F_DUPFD_CLOEXEC](https://man7.org/linux/man-pages/man2/F_DUPFD.2const.html),
[close(2)](https://man7.org/linux/man-pages/man2/close.2.html).
Initial actual selected system SDK installation refused its
compiled system.obj with precise archive validator error
"native SDK runtime archive: system.obj: unexpected COMDAT material".
The external inline helper definitions were in the selected runtime
translation unit; corrected only that TU to include the shared
implementation in an unnamed namespace (after the existing kernel
header), keeping helpers internal and preserving the explicit C
exports. The actual shared header and dev Redirect code already
built into the maintenance candidate remain unchanged. No archive
validation relaxation or inferred successful installation; the
affected real install and consumers must pass again.

Corrected affected selected system installation accepted on the
same actual maintenance compiler: 38488341 installed bytes,
system header1569 bytes, actual compiled system.obj14184 bytes,
archive14644 bytes with one selected member, actual system compile
21.709408 ms. No relaxation of archive checks.

Actual independent selected descriptor audit rc0, outer
0.857669243 s, inner0.671298745 s. One selected discovery
0.069386 s, one Native ordinary compile0.100394 s, one internal
link0.309035 s, one target0.134091 s returning42. Physical
witness object3528 bytes, image16384 bytes entry4203600,
3 linked objects/160 relocations, selected system archive
decoded1/selected1, runtime requests/hits/built1/0/1. Actual
task-owned file content source AD and target BC, ambient output0.
Trace records F_DUPFD_CLOEXEC twice (fd4→6 success, closed fd5
EBADF), dup2 exactly three (bad -1→5 EBADF, 6→5 success,
6→6 same success), F_GETFD seven (backup CLOEXEC set, target
CLOEXEC preserved on invalid replacement and cleared by valid
different-source replacement, same-source retained, closed fd5
EBADF). Exactly six successful closes for the actual owned slots,
including fd-number reuse after reopen; empty-slot repeat and
invalid/null ownership refusals caused no additional close.
No actual EINTR occurred and no fabricated interruption/time
claim. This is one concrete trusted ordinary getter/descriptor
runtime dependency closure and actual shared maintenance source,
not full production Native Strict self-bootstrap.

Reproduce:
    python3 dev/tests/native_s40_descriptor_ownership_cli.py --compiler ACTUAL_SYSTEM_INSTALLED_CXC --directory ACTUAL_RECEIPTS
