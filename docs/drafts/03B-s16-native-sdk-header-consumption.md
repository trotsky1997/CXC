# 03B S16: minimal Native SDK header and runtime material closure

This is the current Linux x86-64 Native SDK, not a hosted C++ SDK,
complete standard-library distribution, or a blanket Strict runtime
proof. The S15 explicit same-file driver/physical root/target identity
remains mandatory. The descriptor now requires all actual minimal
materials; the previous driver-only record is intentionally incomplete
and rejected, not retained as a compatibility fallback.

## Actual minimal materials and discovery/consumption

The fixed `cxc.sdk.v1` native-minimal profile requires the existing
`bin/cxc` native-driver, these eight native-header records beneath
`sysroot/usr/include/`, and the `native-runtime-archive` record
`sysroot/usr/lib/libcxrt-minimal.a`.

- `limits.h`, `climits`: actual target integer maxima, minimum and
  corresponding unsigned limit macros; byte width and plain char
  signedness from Native target predefines. C23/current newer dialect
  widths only in the matching dialect.
- `stdint.h`, `cstdint`: signed/unsigned fixed widths 8/16/32/64,
  selected least/fast integer aliases, intmax and pointer-sized roles,
  corresponding checked target limit/constant macros. Actual compiler
  Native predefines select the fundamental types, notably LP64 long
  rather than same-width long long for int64. No unprovided signal,
  wide-character or general standard-library facilities are claimed.
- `stddef.h`, `cstddef`: actual size_t, ptrdiff_t, Native target
  maximum fundamental alignment type (long double here), C wchar_t,
  NULL, actual builtin offsetof, and C++ nullptr_t. No claim of the
  entire standard header (e.g. std::byte is not part of this slice).
- `string.h`, `cstring`: only actual archive-backed standard
  memory/string declarations memcpy, memmove, memset, memcmp, strlen,
  strcmp and strncmp. The declarations are not authorization to use
  arbitrary pointers; actual ordinary Native runtime test and narrow
  Strict rules remain distinct.

These are original repo-authored standalone slice headers. They do not
include-next GNU or host headers. The profile/root/types and actual
runtime archive are explicit; no checksum is produced or verified.
Every fixed header is physically opened with anchored nofollow checks
as a nonempty bounded regular file (maximum 64 KiB), and the bounded
archive (maximum 1 MiB) is read through the same pinned actual inode.
Its real member/object/link model is checked by the separate installed
archive validator. Missing, wrong-kind, symlinked, oversized and wrong
descriptor components fail before any admitted result. Inspect reads no
header contents; its actual count records eight physical header checks,
actual archive bytes and member count. It never recursively enumerates
the SDK tree.

The consume path returns the exact header bytes with real path and
device/inode identity from the pinned header handle, and the exact
validated archive image. The actual Native preprocessor and linker
consume those images, rather than reopening checked paths, recursively
searching arbitrary SDK descendants or falling back to host headers/
compilers. The header snapshot is bounded and owned in the checked
result, not a promise that a later path lookup will see those bytes.
The handler uses actual path/byte/check counters; header content is
read only in the consumption mode. The correct physical include root
and runtime archive now report actual availability; no future parts
of the SDK are implied.

## Native Strict typed source boundary

Namespace-scope concrete unqualified primitive typedefs required to
parse the real headers are inert declarations, not executable
operations. The checker uses actual Binding, Entity, canonical type,
declaration owner and concrete fundamental type (char/short/long
integer roles, long double and nullptr type), never the spelling of a
standard type or a presumed header filename. Counter
`sdkInertTypeAliasChecks` records these actual declaration checks.
Previous scalar and immutable ref alias rules remain unchanged;
runtime signatures, conversions, expressions, lifetimes and storage
still require the original Native S01–14 proofs. In particular an
admitted std::int64_t or std::size_t alias does not permit an unchecked
64-bit runtime operation, a pointer typedef, or an unproved external
runtime call. The actual current Native Strict scope label remains
`native-runtime-scope-v1`, not full standard-library safety.

## Tests and observation gates

Direct discovery tests use actual existing installed headers/archive
copied only into fixture-owned paths and the current unit's own real
same-file driver inode. The previous S15 path/manifest tests are
migrated intact to the complete profile; old driver-only explicitly
rejects. Missing/empty/oversized/wrong-kind/symlinked header, include
root and archive path, malformed/duplicate manifest and pinned
consume-byte/identity/retained-image checks are controlled and local.
The actual public CXC path tests use the genuine installed driver
inode, complete installed materials, explicit Unicode root, precise
missing/linked header checks and recovery. Only fixture-owned paths
are mutated; no fake archive or detached binary stands in for
successful discovery.

Direct typed tests use actual installed header root; actual public
Native C and C++ ordinary fixtures prove sizes, alignment, LP64
fundamental identity, offsetof and integer literals/macros through
actual compile/link/run42. The real Strict int32/uint32 header consumer
uses actual namespace aliases and must emit the normal checked
Native object and run42. Unproved long-width/local storage, pointer
alias and external pointer function call are controlled compile-only
negatives, as is an unlisted standard header. None may publish or
execute an object. Archive runtime validation, ordinary memory/string
functionality and actual no-host-process trace are also independently
covered by the runtime owner. Source and test draft precede actual
shared S16 build. Exact shared compiler owner initial integration
build failed in its toolchain TU (25,374.054673 ms, exit 2); corrected
necessary resume actually linked CXC, 11,420.375584 ms exit 0. The
actual installer then produced the eight real headers and two-member
archive. No lane4 product repair or second independent compiler build.

- Actual direct discovery/pinned-consumption validator **56/56** passed,
  wall 1.884 s, against the actual shared objects and installed materials.
  Query observed 714 manifest bytes, 64 driver bytes, 32 pathname probes
  at that fixture depth, eight bounded real headers, 3,374 actual archive
  bytes and two validated real members. Consumed header snapshots
  exactly matched installed source, archive image length matched the
  validated read, and retained header bytes did not change when the
  fixture-owned path was modified.
- Actual public SDK path/manifest **15/15** passed, wall 0.085 s:
  three legitimate Unicode/same-file/unrequested-link/recovery
  observations and 12 precise rejects, each rejected with no accepted
  JSON. Each positive observed the same 714 manifest bytes, 64 driver
  bytes, eight headers, zero header-content bytes in discovery-only
  mode, 3,374 archive bytes, two members and 33 path probes.
- Actual Native header public CLI **14/14** passed, wall 0.126 s: C++23
  and C23 target type/size/maximum alignment/offsetof/macros and exact
  LP64 role, plus actual Strict header consumer, all compiled to native
  ELF, linked internally and executed with return 42. The actual
  accepted Strict report observed 24 inert alias checks, six actual SDK
  headers, two emitted functions, one checked runtime call and one
  noexcept function, zero errors/unsafe, validated ABI and object.
  Actual target declarations did not broaden runtime operations.
- Actual compile-only Strict negatives for 64-bit integer and size_t
  local storage 3:5 ("local declaration outside scalar coverage"),
  unproved external pointer call 3:12, and pointer alias 3:5 all
  rejected with CXN0001; no object/execution. An unlisted vector header
  rejected at actual source 1:2 with "include file not found", exit 1,
  no object. First run already rejected correctly, but its test
  expected literal vector in stderr; changed only the test assertion
  to actual exact location/message and retained the initial mismatch.
  No product behavior was relaxed.
- Cumulative direct typed **168/168** actual passed, wall 6.806 s,
  against exact shared CXC objects and the actual installed include
  root (five current header source cases). Inherited public Native
  Strict **171/171** passed, wall 3.809 s: 60 genuine accepted native
  ELF/internal links/executions, 87 Strict rejects, 24 frontend/route
  rejects. No unrelated checks or extra shared compile.

References:
[WG14 C23 draft N3096](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3096.pdf),
[C++ integer type and macro requirements](https://eel.is/c++draft/support.arith.types),
[C++ sizes, alignments and offsets](https://eel.is/c++draft/support.types.layout),
[C++ C library string interface](https://eel.is/c++draft/c.strings),
[AMD64 System V ABI](https://gitlab.com/x86-psABIs/x86-64-ABI/-/jobs/artifacts/master/raw/x86-64-ABI/abi.pdf?job=build).
