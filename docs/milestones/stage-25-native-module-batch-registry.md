# S25 Native module batch identity and retained BMI bindings

The actual batch supports independent primary provider interfaces with the
previous typed C-linkage scalar ABI and real Strict provider body proof.
A provider with an import, unsupported partition, or unproved interface
is refused. Each ordinary importing translation unit still builds its own
semantic declarations from actual selected provider records and carries
actual source import positions. It does not receive provider body safety
and is not reported as Strict. Neither provider text concatenation,
header manufacture, nor a Hosted/GCM fallback supplies the records.

The internal batch registry retains the actual validated Linux-x64 BMI
readback for each provider. It bounds providers (32), decoded bytes
(8 MiB), and exported records (4096) over the selected batch. Exact
provider/module identity, edition, distinct artifact path, actual
readback record extent, and globally unique exported C definition names
are required before retaining any new provider. The existing decoder
already verifies target, individual record signatures and location
shape; the registry does not reserialize or reopen that readback.

A batch import must match a genuinely retained module name, artifact
path and language edition. It borrows the stable actual record pointer
for each selected binding and retains its own import source coordinate.
No unselected provider can become visible. The existing typed semantic
binding and selected-call policy remains in force. Duplicate written
imports reuse the same module within one consumer; different consumers
can reuse one immutable readback while forming separate typed graphs.
The report separates actual physical work (bmiReads, bmiBytesRead,
bmiRecordsRead) from selected logical binding work (bmiRecordsBound)
and cross-batch-retained reuse (batchBmiReuses). Standalone consumers
still perform and report real physical decode. No hash inspection,
cross-unit ownership claim, cache persistence, or incremental invalidation
is added.

Direct registry/loader unit: dev/tests/native_module_batch_registry_unit.cpp,
actual binary encoder, reader and retained pointer checks over controlled
typed signature records; it does not claim these isolated model records
are compiler proof. Independent public CLI:
dev/tests/native_module_batch_registry_cli.py, two actual independent
providers and two ordinary importer sources, repeated import and shared
provider, four actual distinct objects, actual internal link/run42;
global duplicate C export, private-name access, invalid typed argument,
and unsupported provider import refuse before publication. The same actual prior
destination set is also subjected to a true private-name refusal, requiring
all earlier committed outputs remain byte-identical. Recovery uses
fresh valid batch outputs and runs actual linked result. The single shared S25 CXC build and actual acceptance completed.

Reference: standard module primary interface and declaration attachment
https://eel.is/c++draft/module.unit ; import reachability and name lookup
https://eel.is/c++draft/module.import .


## Measured acceptance

The shared production CXC built six C++ units and linked in
12.747813456 s, exit zero. The direct registry and loader unit linked
against these production objects and passed 27/27 observations:
1.646 s compile/link and 0.002 s execution (reported shell wall time).
The independent public actual batch CLI passed 11/11 observations.
Both real batches each produced four distinct validated ELF objects
(7344 bytes total), two provider BMIs written and physically read back
(2 records, 458 bytes), two ordinary importing TUs with zero BMI physical
reads, three retained BMI reuses, four written import requests with one
same-consumer reuse, three actual typed bindings and three selected
imported calls. Initial batch 13.348560 ms, internal link 3.368462 ms,
actual execution returned 42; fresh recovery batch 18.241976 ms,
internal link 3.193771 ms, actual execution returned 42. The prior
complete destination set remained byte-identical after the actual
private-name failure (12.675012 ms). The four separate new-destination
semantic failures all returned nonzero, with no final outputs and no
changed prior artifacts: global duplicate C export, private-name
lookup, invalid argument, and unsupported provider import.

The affected actual standalone provider suite passed 17/17 and
standalone importer suite passed 18/18 on this same production
compiler. The existing S19 typed-fact route passed; the real installed
SDK module-bearing typed-facts workload also passed all nine
invocations, 256 selected direct imported calls and 256 conversion
observations, actual internal link/run42, exact negative diagnostic
locations and identity-budget rejection. The first strace-wrapper
attempt failed before observing a successful exec in this environment;
raw evidence is retained. The documented non-process-audit mode then
passed. This is an actual product workload result, not a process-trace
claim for that environment.
