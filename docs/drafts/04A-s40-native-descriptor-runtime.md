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
Actual selected descriptor evidence pending.

Reproduce:
    python3 dev/tests/native_s40_descriptor_ownership_cli.py --compiler ACTUAL_SYSTEM_INSTALLED_CXC --directory ACTUAL_RECEIPTS
