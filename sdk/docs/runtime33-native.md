# Runtime 33 SDK surfaces

The native SDK now exposes the received runtime components through ordinary
headers and the existing compiled `std` module. Hosted wrappers retain
`include_next`; the native routes use the SDK's actual runtime packages.

The float/double C ABI functions `sinh/sinhf`, `cosh/coshf`, `tanh/tanhf`,
`log10/log10f`, and `roundeven/roundevenf` are registered in `cxlibc`. Their
declarations are available through `<math.h>` for native C and `<cmath>` for
native C++. The hyperbolic and decimal logarithm implementations reuse the
existing SDK exp/expm1/log routines, handle their documented IEEE special values,
and use the SDK errno state for the implemented domain/range errors. Their
approximation error inherits those routines; no unmeasured ULP, correct-rounding,
long-double or dynamic-fenv guarantee is made. `roundeven` uses the represented
binary32/binary64 bits for ties to even, preserving signed zero and the existing
NaN payload; floating exception flags are outside this runtime subset.

`strdup` and bounded `strndup` allocate independent NUL-terminated copies through
the self runtime allocator and report allocation overflow/failure with its
errno. `<string.h>` exposes the C entries and `<cstring>`/`std` expose the native
C++ names. Returned storage belongs to the caller and is released with `free`.

`<filesystem>` adds normal `copy`, `copy_symlink`, and `remove_all`. Tree copying
supports ordinary shallow/recursive directory copies, existing-file options,
directory-only selection, symlink copy/skip and regular-file hard links. It
rejects invalid option groups and recursive destinations inside the source;
followed-directory cycles report an error. Canonical resolution and link
creation retain the existing platform API limits (including Linux procfs for
the current canonical path implementation and Windows link privileges).
`remove_all` treats links as leaves, removes descendants before parents, and
returns `uintmax_t(-1)` on failure in the error-code overload. Filesystem use
does not imply a transaction or a race-free directory snapshot. Under the
SDK's no-exception mode allocation failure retains the existing container
failure policy; error-code filesystem failures still use the normal error API.

`<ranges>` now connects the SDK range extensions. The bundled standard view
algorithms remain available; when that header lacks C++23 zip or slide, the
owned fallbacks supply input/forward zip ending at the shortest source and
forward sliding windows. Views retain references into borrowed lvalues and own
their rvalue view bases. Random-access/bidirectional zip optimizations and a
complete replacement of the bundled ranges implementation are not claimed.

`<mdspan>` exposes `std::strided_slice` with `submdspan` for the existing
strided/default-accessor subset. A strided slice takes an offset, a source
interval extent, and a positive stride; its output extent is the ceiling of
interval extent divided by stride. Existing range/full-extent selections
remain available. The source still owns storage; a subview only borrows it.

The package source lists drive `runtime_sources.py`; its existing public-header
and overlay enumeration installs these new headers and wrappers without a
second hard-coded source table. The ordinary SDK source-test harness registers
the nine received component units and `runtime_library33_module_unit.cpp`.
File-tree cases receive a fresh dedicated root. The mdspan source units now
have real executable entries and use the public static-shape constructor.
No assembly, compiler, application, test or verification command was executed
for this source delivery.
