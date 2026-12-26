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

## Actual first-candidate observations

Recovered the genuine compatible S34 configured cache: nine actual
published changed dev paths byte-identical, 724 actual dependency
records relocated. Normal CXC five C++ compiles plus link in
12.737243556 s, rc0, no product correction/rebuild. Installer
selection unit 12/12 (64218025 ns), actual native system CLI 10/10
(220605179 ns), all first candidate.

Actual independent system installation completed in 143277605 ns:
38369299 total installed bytes; minimal runtime compile 16428391 ns;
selected header 995 bytes; actual ordinary Native system provider
compile 22477461 ns, distinct 12760-byte object, real indexed
13128-byte one-member archive. Selected inspector read the complete
actual system archive, decoded one member, observed one header and
zero header payload bytes, 37 path probes. Unselected inspection
while the actual optional archive was held away passed with zero
system header/archive work; selected inspection of the same missing
archive refused rc2 and no usable report.

Actual authored local child source compiled in 7356019 ns to 1480
bytes, internal link 4140278 ns, 3 actual objects, 2 archive inputs,
3 members decoded and one actual system member selected; 121 checked
input relocations, 7751 text bytes and 12288-byte executable. Actual
parent source compiled in 8688712 ns to 4272 bytes, internal link
3938985 ns, same archive selection and 160 input relocations, 8551
text bytes and 16384-byte executable. Parent real exit42 in 3123769
ns after genuine exclusive creation, bounded binary write/read,
sync, rename, unlink, dangling-link refusal, duplicate environment
rejection, explicit child environment without parent-only entry,
normal child exit42 and exact three captured bytes (including NUL
and 255), missing child refusal, overflow failure/reap and actual
cleanup. The independent public wrappers record additional timing,
timeout, process and syscall evidence separately.

Unselected header compile refused rc1/no object (4163192 ns).
Strict selected direct external call refused rc1/no object
(5388479 ns), actual CXN0001 unsupported at source 2:19 because the
call target lacks a concrete direct checked definition in that TU;
no new Strict exemption. Existing component regressions on same
actual compiler: S34 public Core package15/15 (548883825 ns), prior
S27 core/cx.sdk installer7/7 (475600848 ns), physical module
validation23/23 (93146520 ns), S16 closed consumption boundary PASS
(128351246 ns). No product rebuild for these checks.
