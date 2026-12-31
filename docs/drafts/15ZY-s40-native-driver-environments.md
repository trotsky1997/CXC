# S40 G1 · Native driver environment and host linker boundary

The original AArch64 and Wasm environment objects need the language-only
builtin alias templates and actual target integer definitions. The template
declarations are now shared inline, with their existing signature and bytes,
independent of the maintenance compiler's host directory probes. Target macro
setup continues to use the SDK string insertion interface. Exercise the
original production translation units, including the integer and fundamental
type providers, with a counted command-line tail containing an embedded NUL.

A freestanding compiler still parses host link options and records input
positions. It must not use POSIX host driver discovery, processes or temporary
files. Both operations reject a direct request with InvocationError.
The Linux/macOS hosted maintenance implementation retains its launch, wait and
cleanup logic.

For the explicit Linux x64 C++ freestanding profile, the driver requests
`StandardIncludes::None` before appending the validated SDK paths. This
profile uses the preprocessor's Native Linux LP64 predefines and the existing
x86-64 builtin declarations. It synthesizes the target's atomic definitions
without querying a host compiler. It rejects requests for a GCC installation,
implicit host directories, a hosted standard library, host toolchain queries
and a host link command. The include chain calls `path_identity::read`.
In the Native build this uses the SDK's counted `cx_fs_status` and follows
symlinks. It accepts only the requested kind of file or directory. The
existing pair holds device and inode in that order. The shared equality
check compares both fields. Both builds retain the same precedence and
quote-boundary algorithm.

Run from the CXC checkout with a fresh output directory and a selected Linux
x86-64 SDK. Use --source-string when the selected SDK predates the checkout's
native string insertion API. This selects only that one header and verifies
the actual dependency records. The driver and sysroot remain unchanged.

```sh
python3 dev/tests/native_s40_driver_environments_cli.py \
    --compiler /path/to/selected-sdk/bin/cxc --directory /tmp/cxc-driver-test
```

The three suites use ordinary Native C++23 and the internal linker. Only the
Linux x86-64 driver routines run. They do not generate or execute an AArch64
or WebAssembly program or qualify a full compiler or Strict bootstrap.

## Observed scope

The branch maintenance compiler built with GCC 15 for Linux x86-64 and
its officially installed freestanding runtime ran all suites under Rosetta
with networking disabled and no header overlay. The expanded target suite
compiled `driver/host_environment.cpp` to an 85,744-byte ELF object using the
installed filesystem API. It checked the Native profile and its refusals,
directory aliases, system precedence, the quote boundary and repeated
non-directory inputs. The internal linker accepted the link, identity and
target images (45,168, 32,896 and 139,400 bytes). Each returned 42 with
empty output. These checks execute the
driver setup functions and inspect their output. They do not run a complete
second-generation preprocessor.

The identity suite used two distinct files, a hard link, file and directory
symlinks, a dangling symlink, a FIFO, a missing path and an embedded NUL.
Rejected reads preserved the output key. A separate run checked the two
fields against the caller's `stat` results for the file and directory.
Deliberately replacing the expected file inode produced exit code 9.

Before the host environment object joined the suite, the CP238 maintenance
seed ran under Rosetta in a Linux x86-64 container
with networking disabled. The dependency records identify the checkout's
`cx/native_char_string.hpp` through the single-header include directory.
The host link provider (46,888 bytes) and its fixture produced a 45,168-byte
executable. The original AArch64 (56,264 bytes), Wasm (50,880 bytes), integer
predefines (100,736 bytes), fundamental type (6,696 bytes) and fixture objects
produced a 106,616-byte executable. Both `cxclinker` reports accepted their
inputs and images. Both programs exited 42 with empty output. The link suite
also passed with the unmodified CP238 headers and no overlay.

The check records argument vectors, diagnostics, dependency identities,
ELF type and machine, and the required strong driver definitions. An optional
`--runner` accepts an executable that preserves absolute source and SDK paths
and forwards the program's exit status. The compiler executable is a separate
maintenance input. The earlier CP238 observations apply only to that seed.

For the hosted maintenance controls, Apple Clang 21 on macOS arm64 produced
two programs that both exited 42. The first verifies argument consumption,
actual subprocess exit status and temporary file cleanup. The second links
the hosted environment with its generated configuration and exercises the
same builtin aliases, the native Darwin branch and cross-target macros.
The hosted target control also returned 42 with GCC 15 on Linux ARM64.
The hosted identity fixture on both systems matched the caller's file and
directory identities and rejected the changed inode. The embedded-NUL
check is specific to the Native counted path API.

```sh
set -e
out="$(mktemp -d)"
CXX="${CXX:-clang++}"
CPPGM_BUILD_HOST_CXX="$CXX" perl dev/gen_builtin_host_config.pl > "$out/cppgm_builtin_host_config.h"
fixtures=dev/tests/fixtures/native_driver_environments
"$CXX" -std=c++23 -Idev/src dev/src/driver/host_link.cpp "$fixtures/host_link.cpp" -o "$out/host-link"
"$CXX" -std=c++23 -Idev/src -I"$out" dev/src/driver/host_environment.cpp \
    dev/src/preprocess/macro/feature_probes.cpp dev/src/lex/gnu_builtins.cpp \
    dev/src/driver/aarch64_environment.cpp dev/src/driver/wasm_environment.cpp \
    dev/src/driver/integer_predefines.cpp dev/src/types/fundamental_type.cpp \
    "$fixtures/target.cpp" -o "$out/host-target"
for app in "$out/host-link" "$out/host-target"; do
    status=0
    "$app" || status=$?
    test "$status" = 42
done
```

## Linux x64 maintenance link

The two Linux driver objects for SDK discovery and module BMI use the
same checked pinned-read declarations as the compiler entry. Their
maintenance include path is target-specific. The Linux x64 maintenance
compiler and CPPgm also need the real provider from the SDK runtime
sources. Its separate object and dependency file follow the selected
compiler target, including a Linux ARM64 to x86-64 cross build.
The selected freestanding-runtime build still consumes the archive
provider and canonical headers from its installed SDK.

The selected runtime profile also removes the generated host configuration
prerequisite. The following targeted build ran without a host C++ probe.
Its dependency file contained no generated configuration header, and the
result matched the direct Native host environment object byte for byte.

```sh
set -e
sdk=/path/to/selected-sdk
obj="$(mktemp -d)"
flags="--backend=native --target=linux --compile-device=cpu -std=c++23 --sysroot=$sdk/sysroot"
flags="$flags --sdk-component=freestanding-runtime -ffreestanding -O0 -fno-strict-aliasing"
make -C dev CPPGM_TEST_RUNNER=0 OBJ="$obj" CXX="$sdk/bin/cxc" CPPGM_HOST_CXX=/bin/false \
    CC_FLAGS="$flags" "$obj/dev/driver/host_environment.o"
test ! -e "$obj/generated/cppgm_builtin_host_config.h"
test -s "$obj/dev/.d/driver/host_environment.d"
! grep -q cppgm_builtin_host_config "$obj/dev/.d/driver/host_environment.d"
cmp "$obj/dev/driver/host_environment.o" /tmp/cxc-driver-test/target-4-host_environment.o
```
