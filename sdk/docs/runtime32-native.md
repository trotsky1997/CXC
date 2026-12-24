# Native filesystem, FILE and Unicode runtime surfaces

These implementations use the SDK's own storage, FILE owner and native OS ABI.
Hosted standard-header branches continue to use `include_next`; the native
`<filesystem>`, `<cstdio>`, `<cwchar>` and `<cuchar>` branches expose the APIs below.

| Surface | Delivered behavior |
| --- | --- |
| Filesystem traversal | Owning recursive directory traversal, input-iterator shared state, depth, disable-recursion, pop, and permission-skip options |
| Path resolution | `canonical`, `weakly_canonical`, `relative`, `proximate`, real symlink reads, symbolic/directory-symbolic/hard-link creation |
| Volume information | `space` for existing directories and regular files, capacity/free/available, and standard error sentinels |
| Permissions | replace/add/remove/nofollow, native errors, and the Windows read-only attribute subset |
| File times | Native seconds/nanoseconds C ABI, typed `cx::filesystem` access, standard `file_time_type` and `last_write_time` using the SDK's nanosecond `chrono::file_clock` |
| FILE position and temporary streams | One-byte `ungetc`, seek/tell behavior, owner-captured `fpos_t` with conversion state, exclusive/unnamed temporary files, and native-handle adoption |
| Unicode conversion | One native `mbstate_t` for wchar/UTF-16/UTF-32; incremental input, incomplete/invalid results, surrogate continuation, restartable string conversion, and EILSEQ |
| Wide FILE IO | `fwide`, get/put/unget wide characters, wide strings, byte/wide orientation, EOF/errors, and position restoration on the actual FILE owner |

`stdio_temporary.cpp` does not define a private FILE layout. It creates an OS
resource and transfers it through `cx_stdio_adopt_native`; that owner allocates
the real object and `fclose` releases its resource/storage. Adoption failure
leaves the caller responsible for the handle, and temporary creation closes that
handle on failure. Linux first uses O_TMPFILE, then exclusive creation followed
by unlink where needed. Windows uses exclusive creation and delete-on-close;
its random-name API is the OS BCrypt provider. The normal Windows standalone
driver and native package dependency now include bcrypt.

The native `<cwchar>` surface owns its FILE and `mbstate_t` declarations instead
of inheriting host CRT stream types. UTF-16's public state is a typedef of that
same native `mbstate_t`, not a reinterpreted parallel object. Stream positions
store this type as well. Standard functions share the UTF-8 state encoding, with
separate per-thread internal states for null-state calls. UTF-16 supports
supplementary scalars through the normal high/low surrogate protocol and -3
continuation result. UTF-32 and 32-bit wchar support Unicode scalar values;
16-bit wchar conversions/IO currently cover BMP scalar values, while the UTF-16
API is the path for supplementary characters. Invalid sequences are rejected;
no replacement character or locale-dependent encoding is supplied. This batch
does not claim wide formatted IO or the full C locale conversion family.

Native filesystem operations target Linux x86-64 and Windows64. Linux canonical
resolution opens the caller's path with O_PATH and reads its resolved path from
the current process's `/proc/self/fd`; it therefore requires procfs. An unavailable
OS facility returns its native error instead of lexical-only canonical output.
Windows resolution uses an owning handle and normalized final-path queries.
Windows symbolic-link creation may require developer mode or privilege; failure
is reported. Traversal that follows directory symlinks has the usual cycle
boundary and does not promise automatic cycle elimination.

Windows permission changes expose the read-only attribute rather than a POSIX
ACL implementation. Unsupported changes to synthesized read/execute/special bits
return ENOSYS. Linux nofollow permission changes use fchmodat2 and do not fall
back to following a link on an older kernel. File-time storage precision depends
on the filesystem; the Windows native conversion uses 100-nanosecond ticks.
The C++ timestamp wrapper checks its nanosecond file-clock representation before
converting. Throwing filesystem overloads use the SDK's existing exception or
terminate policy; error_code overloads remain available without exceptions.

The b32 math/allocation/context-sort/time headers and the polymorphic/mdspan
subview surfaces are included in `cx/std.hpp` and exported from `cx/std.cppm`
alongside this group. Runtime manifests assign native implementations to cxlibc
or cxlibcpp. Header assembly also accepts ordinary `.h` public declarations such
as the interpreter's C import header while retaining its existing path guards.

The ordinary SDK harness registers 25 new source cases, including a compiled
standard-module consumer. Filesystem cases receive a fresh caller-owned case
directory; FILE tests use the real runtime rather than fabricated FILE records.
Only implementation, documentation, registration and test source were written.
No compiler, test executable, assembly script, validation, hash or audit was run.
