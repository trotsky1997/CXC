# Allocation in the standalone Linux x86-64 CXC driver

The production Make inventory includes `support/memory/compiler_heap` only
in `CXC_NATIVE_SOURCE_IDS`. In a freestanding Linux x86-64 build the tool
supplies all five C allocation functions. Small requests share pages in
16 size classes up to 4096 bytes. Each class retains at most one empty
page. Large and over-aligned requests use separate allocations. Both paths
pair `cxcrt_allocate` with `cxcrt_deallocate`. The C++ SDK operators
continue to use the public C family. An ordinary program compiled with
this driver still receives the original SDK allocator by default.

Hosted builds and `__CX_NATIVE_SYSTEM_ABI__` builds contribute no private
allocation symbols. The system ABI still selects the system heap. The
standalone allocator permits another worker to consume and release an
owned block after synchronized handoff. Concurrent fork followed by heap
use before exec is outside this contract. A child can inherit a lock held
by another thread.

## Reproduction

Use an installed Native compiler and a fresh output directory. The test
needs GNU nm and readelf on the test host. Add `--runner PATH` when the
compiler or its executables require a launcher.

```sh
python3 -B dev/tests/native_s40_compiler_heap_cli.py \
  --compiler "$SDK/bin/cxc" --directory "$NEW_DIRECTORY"
```

The optional `--direct-oom-data-limit BYTES` also executes the two linked
ELFs **directly on the Linux host** with strace and prlimit, outside any
launcher. Use native execution or a registered binary handler. Choose a
data limit that permits startup and denies an extra 256 MiB. The test
checks the process exit status and two failed anonymous mmap calls with
ENOMEM. A failed startup, a preflight size refusal alone or an accepted
large allocation cannot pass. We used 402653184 bytes in the translated
x86-64 test environment. A 96 MiB limit there prevented Rosetta startup.
An independent hosted GNU 15.2 run on Linux AArch64 worked with 96 MiB.

The same test object links first against the original SDK and then with
the production compiler heap object. Its unresolved names must include
all five C functions and scalar and array new and delete. The driver
also compiles the heap under the system ABI flag and checks that none
of the five definitions is exported. The normal run covers four rounds
of main-to-worker, worker-to-worker and worker-to-main transfer. Two banks
of 4096 slots exercise page exhaustion, reuse, zeroing, non-LIFO release
and reallocations. This gives 98,304 slot lifetimes and 120 counted C++
constructions and destructions. Further cases check alignment up to 64 KiB,
calloc multiplication overflow in both orders, and preservation of both
a 37-byte and a 131,101-byte allocation after failed growth. A separate
private-heap run checks requests of 2^61 bytes before any mapping.

## Observations for the 6w build

Both C0 and N2 completed the ordinary tests and the optional ENOMEM
checks. Each image returned 42. Both compiler versions produced identical
test objects, compiler heap objects and corresponding executables.
The private heap object was also byte-identical to the object in each of
the 719-source bootstrap generations. Its SHA-256 was
`970fb48ac865fe1131d2542f8006372c41c1b4bddbe491595deb076ec8df5414`.
In the regression, both links selected one SDK memory member and two
worker members. The stock link selected one cstdlib member and the
private link selected zero. Both retained the generated runtime's
`runtimeMappedAllocation` flag. That flag alone cannot identify the C
allocation provider.

For the N2 test object, three alternating untraced runs of each executable
had median wall times of 1.376 s with the stock SDK and 0.132 s with the
private heap. Separate `strace -f -c -e trace=mmap,munmap,futex` samples
counted 110,733 and 7,145 mmap calls respectively. The counts include
Rosetta. These figures describe this fixture only. They are not acceptance
thresholds or a prediction of full bootstrap performance.

## Existing S40strict boundary

The provisional allocation fixture in
`dev/tests/fixtures/native_allocation_lifetime/role_main.cpp` compiled
with ownership facts. Linking its unmodified object alone failed with
`allocation obligation selected host.obj allocation extent differs`
on the 6u C0, 6w C0 and 6w N2 compilers. The same physical host.obj
appeared in CP238, 6u, 6w C0, 6w N1 and 6w N2. Its SHA-256 was
`4857b416d3e539d5287368d5aa99492398325724009a333722a6cf0ce5cc963a`.
The existing checker in
`dev/src/native/link/native_strict_runtime_obligation.cpp` pins the
allocation-size and free function offsets at 0x140 and 0x180. In that
object the offsets were 0x150 and 0x190. The last five call relocations
were also 16 bytes later. The first two remained at 0x6a and 0xa9.

Linking the same witness with the real private provider additionally
failed the one-member selected cstdlib closure requirement, with no
image or link receipt published. A separate mixed standalone-worker
and shared-ABI link was rejected at the worker boundary. The original
physical checks remain in force. Revalidating a different host.obj
layout is separate S40strict work. Do not count this provisional
witness as a successful Strict link.
