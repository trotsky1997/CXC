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
