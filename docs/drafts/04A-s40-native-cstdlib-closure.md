# S40 direct actual freestanding cstdlib prerequisite

The actual first CXC entry progressed past selected scoped cstdio,
then refused at original dev/cxc_platform.h <cstdlib>. The actual
existing cxlib cstdlib wrapper unconditionally includes_next the
host standard header; it is not a Native freestanding closure.
The real Linux Capture::prepare uses mkdtemp on a writable
P_tmpdir-based unique capture-directory template. The separate
on_exit route is explicitly __GLIBC__ hosted-only, not selected
Native. Existing runtime environment.cpp getenv requires actual
cx_environment_init startup binding, and termination.cpp exit
requires actual cxcrt_finish and ABI lifecycle. Neither is
invented or announced as available here.

Current genuine direct scoped header cx/freestanding_cstdlib.hpp
declares existing actual alloc.cpp and strto.cpp functionality
and new actual Linux x64 mkdtemp, no include_next or fake names.
Allocation uses the already proven actual host.cpp allocator,
no duplicate allocator implementation. Integer conversion uses
existing real strto implementation and selected errno. No
termination/environment/float/sort/other unsupported cstdlib
advertisement, no whole Strict proof.

Linux mkdtemp implementation uses actual kernel getrandom with
nonblocking entropy request and bounded interrupted/short
request work; uniform 6-bit characters from 64 filename-safe
bytes, six actual X suffix replacements. Explicit mutable
NUL-terminated caller template up to4095 bytes; malformed
template/null/overlimit rejected before OS mutation. Actual
mkdirat with 0700 mode exclusively creates the directory
(umask may reduce permissions), retries only on real EEXIST
collision (128 maximum), bounded EINTR retries. On real
failure restores six X characters, maps actual negative OS
status through existing errno runtime. No weak fallback seed,
no create-open race, no claim to harden arbitrary
concurrently hostile parent directory mutation. Caller owns
the returned directory only on success.

Independent task-local actual unit creates two distinct physical
0700 directories under explicit private base; invalid suffix,
missing parent and null failures preserve caller template/own
nothing. Actual source predicates also verify real zero calloc,
realloc content preservation, aligned_alloc validity,
overflow refusal and actual integer conversion/end pointer/
range error. Direct actual Native CXC ordinary compile of new
mkdtemp and existing alloc/strto/host units plus witness, real
selected errno, internal link and target42; no host fallback.
Actual getrandom/mkdirat audit and real physical task-local
directory modes and names. A required real source/compile/link
or target failure is explicitly blocked (exit2), not a passing
closure or installed <cstdlib> component. No S40 acceptance.

Primary references [mkdtemp(3)](https://man7.org/linux/man-pages/man3/mkdtemp.3.html),
[mkdtemp(3p)](https://man7.org/linux/man-pages/man3/mkdtemp.3p.html),
[getrandom(2)](https://man7.org/linux/man-pages/man2/getrandom.2.html).
Actual first direct scoped ordinary Native gate rc0:
outer1.812996505 s, inner1.661102856 s; actual inspect1,
compile5, internal link1, target1 returning42. Native physical
objects mkdtemp2624, alloc1688, strto4224, host1944 and witness4624
bytes. Actual compile elapsed0.214925/0.161546/0.203946/
0.168062/0.211863 s. Real validated internal link8 objects,
2 archives3 decoded2 selected (base2/1 and errno1/1),
122 relocations, 16384-byte image entry4202256, runtime
requests/hits/built2/0/2, no EH/RTTI. Actual TLS startup
memory8/block24, one TLS relocation. Internal link0.465243 s,
target0.053267 s.

Actual physical distinct task-owned directories two, both mode0700;
actual raw getrandom three calls each six bytes with GRND_NONBLOCK,
mkdirat three calls (two exclusive success and one missing-parent
ENOENT). The target's exact invalid suffix/null/missing parent
preservation assertions, real zero allocation/reallocation data,
alignment/refusal and integer conversion/end pointer/overflow
predicates all passed, zero ambient output. No actual random
collision/EINTR observed, no fabricated retry metric. This proves
only direct scoped ordinary Native cstdlib prerequisite; no
installed cstdlib profile yet and no full Native Strict bootstrap.

Reproduce:
    python3 dev/tests/native_s40_cstdlib_closure_cli.py --compiler ACTUAL_INSTALLED_CXC --directory ACTUAL_RECEIPTS
