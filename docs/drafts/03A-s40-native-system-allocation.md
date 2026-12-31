# Allocation in ordinary Linux x86-64 Native executables

The standalone SDK keeps its original allocation archive, mapping
policy and validation. Explicit shared links through `cxclinker` use
the selected x86-64 glibc for the public C allocation family. The
linker reads and validates the complete pinned cstdlib archive and
excludes the five standalone allocation entries from symbol selection
for the shared executable. SDK C++ operators keep their existing
implementations. The generated `__cppgm_allocate` and
`__cppgm_release` routines call the same imported malloc and free.
The runtime's internal host services retain their paired private
allocation and release operations.

The linker checks every used public allocation symbol. The import
must come from the selected ELF provider with SONAME `libc.so.6`.
The x86-64 default versions are `GLIBC_2.2.5` for malloc, free,
calloc and realloc, and `GLIBC_2.16` for aligned_alloc. A static
definition in this family causes a link failure even if it is the
genuine standalone archive member. Load the selected system ABI
headers with `-D__CX_NATIVE_SYSTEM_ABI__=1` for system consumers.
Rebuild every user of `unistd.h` so that fork uses libc's process
and allocator coordination. The standalone declaration still uses
the Linux syscall. Existing post-fork restrictions in a multithreaded
program still apply.

## Verification

Use a newly installed SDK and the actual libc from its explicit target
runtime. Choose a fresh test directory. A same-path Linux x86-64
runner can be supplied with `--runner`.

```sh
python3 dev/tests/native_s40_system_allocation_cli.py \
  --compiler "$SDK/bin/cxc" --libc "$LIBC" --directory "$OUT/allocator"
```

The two executables return 42 and write `MTSARG` in that order. The
fixture checks scalar and array operators, C allocation, overflow,
4096-byte alignment, exception handling, 128-bit division, thread-local
and static destruction, and a callback that registers another callback.
The system variant also transfers ownership both ways across a joined
pthread and allocates in the child of a subsequent single-threaded
fork. The link proof records the real SDK members, selected versioned
imports, library content identity, ELF readback and the value of
`runtimeMappedAllocation`. The latter is true for the standalone
fixture and false for the shared fixture. Both retain worker leases
and thread-local runtime state. A third link with the genuine
standalone allocation object must fail without producing an image or
accepted proof.

This covers ordinary return from main. Direct calls to the imported
libc exit function do not drain the Native runtime's callback list.
This check supplies no general shutdown, replacement allocator,
over-aligned C++ new, interposition or Strict heap-safety guarantee.
