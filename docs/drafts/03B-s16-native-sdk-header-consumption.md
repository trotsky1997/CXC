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
shared S16 build; observed counts/timings follow.

References:
[WG14 C23 draft N3096](https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3096.pdf),
[C++ integer type and macro requirements](https://eel.is/c++draft/support.arith.types),
[C++ sizes, alignments and offsets](https://eel.is/c++draft/support.types.layout),
[C++ C library string interface](https://eel.is/c++draft/c.strings),
[AMD64 System V ABI](https://gitlab.com/x86-psABIs/x86-64-ABI/-/jobs/artifacts/master/raw/x86-64-ABI/abi.pdf?job=build).
