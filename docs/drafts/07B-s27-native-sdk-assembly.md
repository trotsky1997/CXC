# S27 actual Native SDK component assembly

The supported target is Linux x86-64 / SysV / ELF64. The component matrix
is intentionally explicit: the core requires the actual CXC executable,
in-process compiler/linker/runtime, eight existing Native headers and the
real two-member runtime archive. Selecting `modules` adds only the
independently built named C++23 module `cx.sdk` and its distinct native
ELF object. The module exports fixed scalar C-linkage min/max utilities;
it is neither `std` nor a full standard-library module. No cross-target,
Hosted fallback, external frontend, registry or CPS model is implied.

```sh
python3 sdk/install_native_minimal.py --compiler /actual/cxc --root /new/core --target linux-x64 --json
python3 sdk/install_native_minimal.py --compiler /actual/cxc --root /new/modular --target linux-x64 --component modules --json
/new/modular/bin/cxc sdk inspect --root /new/modular --target linux-x64 --json
/new/modular/bin/cxc sdk inspect --root /new/modular --target linux-x64 --component modules --json
```

Core is the default (or explicit `--component core`); the modules
selection includes core. Unknown/duplicate selections and unsupported
targets fail before assembly. The manifest lists only installed
components with their precise kinds. The core and modular profiles are
different current assemblies, not a backward compatibility mechanism.
Installation stages both real runtime objects and assembles the actual
indexed archive. The optional provider is compiled exactly once using
the Native Strict C++23 provider route; its accepted typed module and
object facts, ABI and safety receipt are required before publishing the
actual BMI/object. Temporary receipts/build objects are not installed.
The existing no-replace atomic directory publication remains in force;
selected discovery of the staged and installed roots must both succeed.

The new assembly capability is `native-sdk-components-v1`. Discovery
reports actual installed and selected components separately. Core-only
discovery or normal core compile does not read the optional module
payload; selected modules require bounded, real decoded BMI and matching
physical ELF validation. A selected snapshot is not a tamper-proof SDK
certificate. Ordinary explicit import resolves the real typed BMI and
uses the actual installed object at internal link. No imported-body
Strict proof is added. Existing source diagnostics/backends stay
unchanged.

Work is reported from actual installed bytes, two core runtime objects,
optional compiler invocation duration, actual module bytes and records,
real path probe and payload read counts. No speculative performance claim.
Tests include actual fresh core and modular installs, controlled
unsupported selection/target/existing-root refusal, core-only query on
modular root, independent module validation and real consumer execution.

## Actual first-candidate S27 observations

The exact S26 configured cache was restored (723 actual dependency files
relocated); the actual normal S27 increment performed 10 C++ compiles plus
one link in 11.772915241 s, rc0. The pure installer selection unit passed
6/6. The actual installation CLI passed 7/7 on that one binary without
product correction; the core and modular installation each used real
two-member runtime archive production (2984 object bytes, 3374 archive
bytes, 8952 header bytes).

| actual selected closure | installed bytes | runtime compile ns | module compile ns | BMI bytes | module ELF bytes | module records |
|---|---:|---:|---:|---:|---:|---:|
| core | 38245600 | 15779237 | 0 | 0 | 0 | 0 |
| core + modules | 38248483 | 15935551 | 5812243 | 348 | 2392 | 2 |

The actual modular delta is 2883 bytes (including 143 manifest bytes),
not a claimed standard-library installation. The selected query read the
857-byte manifest, 64 driver bytes and 3374 archive bytes, 348 BMI bytes
and 2392 module object bytes, 2 typed export records, 39 path probes.
Default core query on exactly that modular root retained the same manifest
but made 33 path probes and read zero optional BMI/object bytes/records.
The actual fresh core manifest contained 714 bytes and 33 probes.
Observed install wall durations were 115471919 and 106872573 ns, and the
modular-root unselected query wall 2004040 ns; these are actual single
observations, not controlled performance rankings. Unsupported/duplicate
component selection, unsupported target and existing-root replacement
all returned 2; the previously installed bytes/root were preserved.

The shared actual BMI export-record serialization change also passed the
directly affected previous real standalone Native provider 17/17
(136249911 ns), importer 18/18 (126218639 ns), and installed-core batch
provider/importer 11/11 (129451971 ns) CLI gates. These are tests of the
same exact S27 compiler, not an old binary or extra product build.
