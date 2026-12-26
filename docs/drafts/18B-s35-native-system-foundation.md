# S35 Native local system foundation

Explicit system selection is an independent Native Linux x64 SDK
component: actual installed C++ ABI header and a real one-member
archive produced by the Native compiler, validated exact callable
definitions and GNU symbol index. Default base and other independent
profiles never probe this optional material; explicit selected
compilation pins the bounded header, and selected linking consumes
the validated pinned archive using the genuine internal linker.
Actual archive/member selection reported separately. No hosted CRT,
shell or PATH fallback. Not a general operating system sandbox.

Current local resource contract follows the actual Linux
[open/openat](https://man7.org/linux/man-pages/man2/open.2.html),
[renameat](https://man7.org/linux/man-pages/man2/rename.2.html) and
[wait](https://man7.org/linux/man-pages/man2/wait.2.html) semantics.
Only an explicit caller-owned directory (current or one safe leaf)
and bounded safe leaf names, no traversal; nofollow/CLOEXEC, exclusive
creation mode0600, regular status before reading and before same-dir
rename/unlink. Read/write cells capped at 64 bytes, actual negative
OS errno or count, no guessed success. Caller owns mutations of its
directory, no claim of race-free adversarial directory management.

The synchronous child operation opens only a named local regular
executable ELF in the supplied directory, no links, setid, scripts,
PATH lookup or shell; actual exec uses pinned descriptor. The caller
supplies one optional bounded argument, up to eight explicit bounded
environment entries, no ambient inheritance. Bounded combined output
(64 bytes), a 2s monotonic deadline, actual exit/signal from wait;
cleanup and reap the actual child even overflow/timeout, no process
tree or sandbox claim. The receiver reads the explicitly supplied
startup envp vector only, validates full count/name/duplicate bounds
before copying. All fixtures are authored benign local child programs,
not untrusted executable inputs or arbitrary command automation.

External system calls remain ordinary Native. Strict unknown external
body/pointer proof fails closed with no object; no invented syscall
proof. The actual direct CLI tests inspect unselected/selected material,
compile/link actual native child/parent and check file state/explicit
environment and return42. Independent public CX wrappers and actual
resource/child lifecycle instrumentation have separate evidence.

Actual first-candidate observations follow.
