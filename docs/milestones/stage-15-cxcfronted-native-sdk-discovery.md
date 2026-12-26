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

## Actual final S15 evidence

From actual published S14 d6ad7f32034210ed290fe10c4a6b63ca4f63e273,
recorded 2819 byte-identical prior source timestamps, 60 changed/new
source files and 710 dependency file retargets. Actual single recovery
build ran 78 CXX actions and linked in 30109.955 ms, exit zero. This
is recovery from the older S12 cache, not a normal S14-stage increment
or a controlled timing comparison.

Exact public query route, version capability/known-other-target omission,
seven explicit command rejection controls and actual discovered
Native Strict→ELF→internal link/run42 passed (0.086482 s).
Real query read 200 manifest bytes, 64 ELF header bytes, 13 actual path
probes. Recovered S14 genuine ordinary runtime/EH/RTTI/TLS/helper
workload (0.097963 s), prior S11 verified ELF O0/O1 (0.070306 s) and
S13 native link transaction (0.084295 s) passed; no SDK header
consumption added. No rejected program executed.

Independent direct path/manifest/ELF validation 44/44 passed
(1.439 s), public CXC directory/path validation 11/11 (0.174 s):
three actual accepted Unicode-root/deferred optional directories/
recovery cases, eight precise rejects without accepted JSON.
Actual accepted counts 200 manifest bytes, 64 driver bytes, 19
unit / 20 public path probes reflecting actual different root depths.
Independent bounded-work CLI 10/10 (two accepted, eight reject)
observed identical full report and exact 201 manifest bytes, 64
header bytes and 13 path probes before/after adding 2048 unrelated
files. No tree scan or needless component path work measured. First
different-driver fixture matched only alternative diagnostic wording;
the real producer precisely rejected the mismatched running CXC,
so pin that actual error and retain the first test receipt. Final
minimal/noise elapsed3.106569/2.208420 ms are single observations,
not a speed claim. No producer correction or speculative optimization.
