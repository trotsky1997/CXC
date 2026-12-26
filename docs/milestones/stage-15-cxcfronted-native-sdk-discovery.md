# S15 Native SDK target/layout/component discovery

Exact published S14 source. Native-only discovery of the minimal
current real Linux x86-64 CXC SDK layout, not SDK installation,
header/library preparation or consumption, module packs, or full
foreign toolchain availability. Explicit root and target are required:
`cxc sdk inspect --root PREFIX --target linux-x64 --json`.
This action precedes the ordinary compilation backend chooser and cannot
execute a discovered program, search PATH, run external compiler,
linker or probe, or use a hosted fallback. The discovered driver must
be the currently executing actual Native CXC file, not another file
with the same basename. CXC's selected target model supplies actual
Linux, SysV AMD64, Itanium C++ word/ELF64/pointer/long facts.
Capability metadata in the existing CXC version JSON indicates this
actual Native Linux x64 discovery implementation; previous safety
and link scopes remain unchanged.

Reuse the conventional `share/cxc/sdk.json` inventory coordinate and
`cxc.sdk.v1` schema with clean distinct profile `native-minimal`.
Required fields: version 0.1.0 matching driver, host linux, triple
x86_64-pc-linux-gnu, frontend bin/cxc, sysroot sysroot, and exactly
`files:{"bin/cxc":{"kind":"native-driver"}}`. The native profile is a
typed layout declaration, not Hosted digest records. No SHA/hash
computation or verification, no full binary content-integrity claim.
Pin real root and required descendants with anchored nofollow open,
real regular manifest/driver and physical executable mode, compare
actual inode/device of the running image and the required driver,
read bounded ELF header. Explicit sysroot directory must actually
exist; do not enter it or scan unrelated files. Whole malformed
descriptor, symlink/missing/incompatible/wrong target or mismatched
running driver rejects without publishing positive JSON. Manifest and
path work bounded. Primary references:
[ELF header](https://gabi.xinuos.com/elf/02-eheader.html),
[x86-64 psABI](https://gitlab.com/x86-psABIs/x86-64-ABI),
[Linux openat](https://man7.org/linux/man-pages/man2/openat.2.html).
Discovery reports a directory only, not application of sysroot include
and library search semantics; actual SDK installation is S16.

Report one accepted object with cxc.native-sdk-discovery.v1,
native-sdk-layout-v1, canonical absolute root/manifest/driver/sysroot,
same-file identity (not content attestation), actual components:
driver file, frontend/linker/runtime in-process same actual executable,
sysroot directory. Header and library components explicitly deferred,
unavailable, no paths. State existing Native runtime initial-thread TLS
and Strict/link scopes, not complete C++/library conformance. Work
counters actual manifest bytes, actual path probes and bounded driver
ELF-header bytes. No directory-tree scan. Tests use copied actual
source-built CXC, real minimal descriptor, physical directory and
negative controls. Verify previously established native source/Strict
ELF/link execution on the discovered file with no headers, not an SDK
consumer test.

Cloud recovered to prior actual S12 snapshot despite S13/S14 formally
published and preserved receipts; materialize only exact released S14
dev/scripts/docs and build inputs. Reuse older actual S12 objects only
where each associated source file is byte-identical; preserve those
source timestamps, set changed/new files current, retarget actual .d
dependency records. The resulting build is actual cache recovery,
not a normal S14→S15 incremental baseline. No hashes, no opaque
stale object reuse. Tests and drafts frozen before shared build.
