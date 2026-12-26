# S36 Native bounded loopback readiness and transport

Independent explicit network SDK component includes actual bounded
header and real one-member archive, produced by the Native compiler.
The base and previously independent system/Core/module profiles retain
their actual separate selection and never read the unselected optional
network payload. Selected Native compilation pins the actual header and
the internal linker selects the actual validated archive. Actual
selected archive/member facts, no hosted fallback.

The ordinary Native API does not accept an arbitrary network address,
hostname or port. The actual caller-owned live IPv4 TCP listener binds
only 127.0.0.1 with port zero; the kernel-assigned local port is
observed, and connect derives only the verified live listening socket's
actual loopback address. Accept verifies actual local peer, no network
scanning, external target, or general-purpose remote transport.
Nonblocking sockets with close-on-exec, actual partial send/receive per
call <=64 bytes, negative OS error (including would-block), and actual
half-close/EOF/resource closure. Caller owns socket handle lifetime;
not an adversarial sandbox or an arbitrary descriptor abstraction.

See Linux [poll](https://man7.org/linux/man-pages/man2/ppoll.2.html).
Explicit readiness events are read and/or write, bounded timeout
0..2000 milliseconds to one monotonic deadline across interruptions;
timeout returns zero ready bits, EOF/HUP is readable, no fake writable
after HUP, actual errors are returned. Kernel timer/scheduling can
overrun a requested timeout. Explicit cancellation before calling poll
returns -125 and no poll, not a claim of asynchronous interruptibility
or a hidden worker. Higher-level event queue ticket cancellation and
bounded backpressure are separate actual public CX operations.

The direct CLI evidence exercises actual base/selected material,
ephemeral loopback admission, bounded timeout/pre-wait cancellation,
actual local binary payload in both directions, genuine half-close,
EOF, cleanup and internal ELF program returning42. Strict unresolved
external system body remains rejected without publishing an object.
No general HTTP/async proof; the public bounded local HTTP parser and
actual loopback transport have their own independent native evidence.

Actual first-candidate observations follow.

## Actual first-candidate observations

Recovered genuine compatible S35 configured objects and source:
13 formal changed dev paths byte-identical, 724 actual dependency
records relocated. Normal CXC build five real C++ compiles plus link
in 11.162402057 s, first rc0, no correction or rebuild.
Actual selection unit14/14 (71996385 ns); actual selected loopback
CLI9/9 (273337002 ns), first pass. Actual network installation
38367472 B/207221452 ns, base runtime compile 18488203 ns; public
header 818 B, actual provider compile 14090357 ns, distinct ELF
object 6768 B and indexed one-member archive 7046 B. Selected
inspection observed 37 path probes, one header of actual extent
818 B, zero header payload bytes, complete 7046 B archive and
one real decoded member; previous system optional work zero.
Base selection while actual archive was held away accepted in
3560423 ns with zero network work. Selected missing archive refused
rc2 in 2268702 ns; separate system profile selection refused rc2
in 1568745 ns.

Real ordinary Native local witness compiled in 8429652 ns, 2800 B
object. Actual internal link 4269834 ns, 3 objects, 2 archive
inputs, 3 members decoded, precisely one actual network member
selected; 86 input relocations, 4887 text bytes, ELF executable
12288 B. Actual target returned42 in 2022484 ns after genuine
ephemeral 127.0.0.1 listener, bounded positive timeout, explicit
pre-cancellation, known listener-only connect/accept, would-block
and invalid-capacity refusals, two binary messages (including NUL
and 255), write half-close and readable EOF, all three socket
resources closed. Independent actual syscall and public queue/HTTP
transport tests have separate instrumentation. No external address or
target is supplied or used.

Unselected SDK header compile refused rc1, no object, 4658946 ns.
Selected Strict unresolved external call refused rc1/no object
5680743 ns, actual CXN0001 unsupported at user source 2:19,
call target is not a concrete direct checked definition in this
translation unit. Prior directly affected S35 system SDK/runtime
actual CLI10/10 (285534491 ns) on the same first compiler. No
product recompilation for that regression.

## Actual bilateral EOF defect and narrow correction

The independently authored local real stream initially exited31
after both endpoints completed write shutdown. Actual host trace
showed poll(POLLIN|POLLHUP), current local endpoint and stream
type still valid, then getpeername ENOTCONN. The previous runtime
returned that error without asking the kernel for the actual final
receive. A source-only runtime correction retains at most 64
minted peer-verified connection identities (actual descriptor,
fstat device/inode), in this ordinary single-thread ownership
scope. Capacity failure closes the newly created descriptor
before returning negative EMFILE. No arbitrary descriptor
adoption, no widening of send/connect or general socket access.
A stale mismatched inode cannot justify the terminal exception.

Only ENOTCONN on a still-exact minted connection, valid local
stream and immediate actual terminal HUP allows a single
non-consuming MSG_PEEK|MSG_DONTWAIT receive into scratch. Only the
actual kernel zero result returns EOF; nonzero data is neither
consumed nor copied to the caller. Actual close forgets the
record. The new direct fixture tests bilateral shutdown/EOF
without modifying the caller buffer, closed/listener refusal,
64 real connections, 65th connection capacity refusal and
cleanup with subsequent real connection reuse. This is not a
general asynchronous or multi-thread descriptor registry.

Corrected actual observations follow; compiler executable unchanged.

Corrected same existing CXC actual SDK install 212430805 ns,
38369512 bytes; real runtime provider compile 18017506 ns, distinct
8808-byte ELF object and indexed one-member archive 9086 bytes.
Actual final direct CLI12/12 in 300758024 ns. The bilateral
witness compiled in 9624367 ns to 3056 B, actual internal link
3382515 ns, 3 objects/2 archive inputs/3 decoded members/one
selected network member, 107 actual input relocations,
6215 text bytes and 12288-byte executable, actual return42 in
1867746 ns; second terminal receive returned actual EOF and
the caller's sentinel byte was preserved. Actual capacity
witness compiled in 6345134 ns to 1920 B, internal link
3520952 ns, same genuine archive selection, 92 relocations,
5559 text bytes and 12288-byte executable, return42 in
2901878 ns after real 32 client/32 accepted sockets, 65th
connection refusal, caller-owned closures and successful
subsequent connection reuse. Selected missing payload and
independent-system selection still refuse, unselected base
still admits no optional work, Strict unknown external still
refuses no object. Compiler binary unchanged; previous compatible
configured compiler cache remains actual. The data needed for
fresh corrected installation is the changed runtime source;
no CXC or CX product rebuild.

## Actual queued-data-after-bilateral-shutdown defect and correction

The independently authored eight-session real local HTTP fixture then
exposed a second genuine terminal-state case: the server received
the entire request and its EOF, sent the complete 122-byte response,
and both write halves actually shut down. The client observed
POLLIN|POLLHUP and ENOTCONN from getpeername on the exact still
minted fstat-verified socket; the terminal peek returned one actual
queued byte ('H'), not EOF. Rejection lost the valid pending response
and the actual independent target exited3. This initial corrected
runtime observation is preserved separately.

The existing exact minted connection, current local stream and
terminal HUP preconditions remain required. Only that narrow
terminal receive path now performs a genuine nonblocking bounded
receive into a 64-byte scratch, capped by requested size. An actual
nonnegative count inside the requested extent transfers only those
bytes; the actual zero positive-capacity receive establishes EOF.
Errors and impossible counts do not modify caller bytes. No extra
peek or duplicate receive; no admission of unowned, mismatched or
nonlocal socket identities, or loosened send/connect. The direct
fixture now closes both write halves BEFORE reading the real queued
reply and then verifies actual EOF without modifying its sentinel.
Compiler unchanged, source-only actual runtime reinstallation.

Final actual observations follow.

The second source-only actual correction installed in 206896607 ns,
38369560 B; real Native runtime provider compile 19436028 ns,
distinct ELF object 8856 B/indexed archive 9134 B. Direct final
CLI12/12 (292534176 ns), first candidate; unchanged exact compiler.
The reordered queued-reply source compiled in 7254807 ns, 3056 B
object, internal link 3266272 ns, 3 actual objects/2 archive inputs/
3 decoded members/one network member selected, 107 relocations,
6263 text bytes, 12288 B executable. Actual target returned42 in
2035743 ns after both write halves shut and then the receive of
actual queued binary data, actual EOF and retained sentinel.
The genuine capacity witness also passed again with a 1920 B object,
8562938 ns compile/3396220 ns link, 92 relocations, 5607 text bytes,
12288 B executable, actual42 in 2117600 ns. Existing base/selected
component controls and Strict unknown still pass without admitted
unsafe object. The direct fixture is measured source-level witness;
the independent syscall trace establishes terminal ENOTCONN and
actual queued receive observation separately. No duplicated CXC
product build, compatible compiler cache remains unchanged.
