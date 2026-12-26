# S25 — Native module batch and retained BMI management

This stage is the genuine single-process batch of the existing Linux x86-64
CPU C++20+ native module interface/provider and ordinary import consumer
subset. The provider still passes the actual S17 typed/Strict source,
LowIR/ABI/machine and ELF object gates. It exports the existing selected
explicit C-linkage scalar functions, with global-module attachment; private
helpers do not become exported. The current provider cannot itself import
another module; cyclic or unresolved provider imports fail closed. A batch
may contain 1..31 independent providers and 1..31 ordinary importer TUs,
at most 32 total, so multiple consumers genuinely reuse the same readback.
Consumer typed import/call and actual ELF relocation checks are unchanged
in strength. Ordinary consumers' provider-body safety remains unproved,
not a Strict certificate. A Strict whole-batch request rejects explicitly.

The canonical single driver request is `-c --backend=native --target=linux
--compile-device=cpu -std=c++23 --module-batch=/absolute/request.tsv
--module-batch-facts=/absolute/report.json`, optionally the genuine selected
Native SDK sysroot, with no positional source, primary output or independent
provider/importer flags. The bounded manifest has the literal first line
`cxc-native-module-batch/1` and tab-separated records:

- provider, module-name, absolute source, independent object, Native BMI,
  existing provider facts, actual provider safety report
- importer, absolute source, independent object, existing import facts,
  comma-separated explicit selected provider module names

Paths are canonical absolute ordinary UTF-8 files or new regular
destinations in existing ordinary directories. Actual regular file identity
and exact path checks reject duplicate aliases including hardlinks;
no manifest/output/source alias. Bound manifest bytes 256 KiB and individual
path bytes 4096. All named providers are selected by at least one consumer,
no missing/unused mapping. Rows may interleave, but actual independent
providers execute first in declared relative order, then consumers in
declared relative order. The actual provider and importer ASTs resolve
module identity/import declarations and typed binding; no source inspection
is repeated to fabricate a graph or concatenate source. Distinct actual
consumer maps must match the source's imported module set exactly. Other
module forms remain unsupported.

The provider's actual serialized staged BMI is read back exactly once,
compared to its actual typed output and retained by stable in-process
identity. The bounded registry (4096 total exported records, 8 MiB total
BMI bytes) rejects globally ambiguous exported C symbols and wrong module/
edition/path. Subsequent consumers borrow the same actual decoded record
addresses but bind each into its own new semantic graph; they do not reopen
or re-decode a BMI, nor share mutable entity bindings. Each provider produces
a distinct real ELF object and complete Native BMI; each consumer a distinct
real ELF object. No object masquerades as multiple modules. Existing Native
linker uses the resulting objects as actual inputs, independent of the
batch metadata. No GCC/Clang PCM/GCM or Hosted fallback.

An outer transaction stages every declared output and batch facts; the
existing individual producer/consumer verification happens within private
stages. Actual final output paths are used in each per-unit report, not the
temporary names. Final publication occurs only after every selected unit
is compiled, every provider readback is retained and every report is
written. A compilation/identity/parse failure leaves prior complete
regular files intact and does not publish new artifacts. Adjacent
transaction rollback retains prior files if a publication step fails.

The actual aggregate report schema is cxc.native-module-batch.v1,
scope native-module-batch-v1, target linux-x64, actual cxxEdition,
validatedObjects and validatedBmis, ordinary-native / bodySafety unproved.
Actual units have source, object, facts, objectBytes and elapsedNs; providers
also module, bmi, safetyReport, bmiBytes, exportedFunctions; consumers
imports, importRequests, bmiReuses, typedBindings, importedCalls. Aggregate
providerUnits/importerUnits/unitsCompiled, manifestBytes/pathChecks,
bmiWrites/bmiWriteRecords/bmiBytesWritten count actual distinct provider
encodings, bmiReads/bmiReadRecords/bmiBytesRead count physical readbacks,
bmiReuses counts actual consumer-module lookups reusing validated retained
records (including first consumer); moduleReuses separately counts repeated
source import requests within a consumer. importRequests/typedBindings/
importedCalls/objectBytes retain actual work, elapsedNs actual monotonic
batch preparation/compilation/staging interval before final publication.
Per-importer bmiRecordsRead/bmiReads/bmiBytesRead are physical, zero for
in-memory batch reuse; bmiRecordsBound and bmiBytes report logical selected
records and byte extents, batchBmiReuses actual retained modules. Existing
separate ordinary import remains a physical read path. No persistent
cross-invocation BMI cache, S26 source invalidation or general named-module
ABI beyond the prior scope.

Actual direct manifest/registry units, original provider/importer
regressions and a real multiple-consumer linked workload follow the sole
shared source incremental CXC build.

## Actual first shared source build and native results

The real S21 configured CXC cache was restored from the actual durable
cache archive (47,992,929 compressed bytes, 254,838,437 expanded regular
file bytes). Formal S24 differs from S21 in documentation only, not dev
source; the same real dev source and object timestamps were retained.
720 actual dependency files had their genuine old task path relocated to
this stage, not synthesized; SDK installer/header/runtime source and drafts
came from formal S24. The initial time-wrapper command failed before
invoking make because /usr/bin/time was unavailable. The corrected actual
normal incremental make executed six C++ compilation actions and one CXC
link in 12.747813456 s, rc0, -j4 on the actual available nine-core machine.
One new nonfatal formatting warning in the JSON writer and prior warnings
are retained in the real build log; no unnecessary rebuild for formatting.

Direct manifest production unit linked the actual final batch and BMI
objects and passed 12/12 (1.549986139 s compile/link, 4.208719 ms run).
The genuine separately installed SDK accepted 38,105,992 installed bytes,
eight authored headers and two actual runtime archive members; actual
runtime object compilation 15,538,384 ns. Its minimal one-request batch
had an importer row first, one actual provider and one actual importer
compiled provider-first. Actual 756 manifest bytes, 10 path checks,
one BMI write and real readback (169 bytes, one record), one borrowed
consumer-module mapping, two actual import requests / one repeated
source import, one typed binding / one actual selected call and 3264
distinct ELF object bytes. Actual aggregate preparation/compile/staging
6,998,801 ns; command 10,851,153 ns, actual Native internal link 4,086,822 ns
and target exit42. This is not a controlled speed comparison.

The independent production registry/loader unit passed 27/27, linking the
actual final objects (approximately 1.646 s compile and 0.002 s run).
The distinct actual semantic batch suite passed all 11 invocations:
2 providers and 2 ordinary consumers (one main and one helper), 4 actual
objects, 2378 manifest bytes, 18 path checks, two actual complete BMI
writes/readbacks totaling 458 bytes and 2 records, three retained module
lookups, four actual import requests / one repeat, three typed bindings
and three selected calls. Actual separate object bytes 7344, batch elapsed
10,532,642 ns (outer13,348,560 ns), real internal link rc0 3,368,462 ns
and joined target exit42. Per consumer physical BMI reads/bytes/records
all exactly zero, logical binding records 1 and 2, actual retained lookups
1 and 2. Same-destination private-name refusal preserved previous complete
artifacts, and duplicate global C exports, private name, wrong import
signature and unsupported importing provider all actually rejected.
Fresh recovery independently produced the same record/object counts and
real link/run42. No fabricated BMI or persistent cache.

Affected actual standalone provider 17/17 and importer 18/18 passed. Prior S19 typed facts route passed, and the same module-bearing installed SDK semantic fixture passed 9/9 using its explicit non-process-audit mode. Initial strace wrapper failed before executing a compiler, retained without any claim of a process trace.
