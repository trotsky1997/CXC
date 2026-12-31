# S40 actual same-process Strict module program (narrow prerequisite)

This is current S40 implementation work, not completion of the full
CX/CXC own-source bootstrap. Existing ordinary Native independent
provider/importer batch remains separate, and standalone Strict
compilation with an external BMI still rejects unproved bodies.

Explicit Linux x86-64 CPU installed Native C++20+ invocation:
--strict --strict-module-program=ABS_MANIFEST -c -o ABS_OBJECT
--safety-report=ABS_JSONL --ownership-facts=ABS_JSON. The bounded
manifest header is cxc-native-strict-module-program/1. A provider row
is provider, module name, physical absolute source, separated by tabs.
An importer row is importer, physical absolute source, comma-separated
module names. Two to 32 independent local units, all providers mapped,
distinct ordinary canonical physical paths including manifest and
outputs, no external BMI or positional source, no arbitrary proof
sidecar. ASCII path profile is deliberate; unsupported identities
reject.

The existing provider typed AST policy produces actual C-linkage
scalar records and joins each export to its actual lowered definition.
The records are encoded and decoded in memory by the existing BMI
codec, retained only within the current invocation. No separately
published BMI or object is asserted to prove a body. Every importer
uses the normal actual parser, typed binding and selected call
validation. The prior S20 live source cross-unit summary is restricted
to exact imported FunctionEntity identities for the current semantic
arena, not merely a symbol spelling or user mapping. Provider access
to another provider remains unproved, and an importer cannot use
a manually declared different provider export without a real
imported binding. The temporary entity set is retired before the
arena dies. All source bodies are lowered into the same actual
Program and use the existing S20 physical call-edge, CFG,
initialization, integer, machine, ABI and serialized ELF proof.
The observed imported call count must agree with checked cross-unit
source edges. Stage output publication waits for the combined
object and ownership receipt, never a partially proved provider.

The ownership receipt adds moduleProgram scope
native-strict-module-program-v1, actual manifest extent, provider
and importer counts, retained interface read-back records/bytes,
typed bindings, selected imported calls, reuse and per-unit facts.
No separate published BMI/objects are claimed. Ordinary S25 contract
is unchanged. Named-module definitions beyond this independent
scalar profile, partitions, imported provider bodies from other
invocations, arbitrary classes/templates/Std and other currently
unproved source remain unsupported. Full own-source closure is
still blocked by real unresolved compiler and runtime dependencies.

Direct manifest parser unit exercises valid request and invalid
header, duplicate/unknown/multiple mapping, output/source alias,
output identity and duplicate source. CLI fixture compiles real
provider with private function and importer together, validates
actual combined safety and ownership evidence, uses native internal
link and executes the target with exit42. Actual private/unknown
name/body, unsafe provider, bad mapping, external BMI and an
otherwise available but not imported provider body reject while
preserving previously accepted combined object/ownership artifacts.
Recovery recompiles exact original group. Measurements pending
coordinated actual next shared compiler.

## Actual current candidate

Same sole 80 C++ units and link normal maintenance CXC increment
54.772564346 s; fresh core SDK 91.581481 ms. Direct actual gate
11/11 first pass 99.733542 ms. Actual closed-source group two units,
3 functions, 3 call edges (2 cross-unit), 3 summary builds/reuses,
1 provider+1 importer, 134 actual decoded interface bytes/1 record,
1 typed binding, 2 imported calls, 1 interface reuse, manifest162 B.
Actual accepted object2792 B, CFG23 nodes/27 visits, machine3 functions/
33 instructions and 26 checked relocations, actual internal link and
native executable target42. Controlled unimported provider, private
identifier, unknown module, unknown body, unsafe provider, unknown manifest
and external BMI all refuse and preserve actual prior object+ownership
material. Restored group accepted. Direct unit8/8, final actual unit link
includes actual native_module_bmi.o (initial harness missing-object link
error retained; no product edit); compile/link1.742449871 s, run5.811888 ms.
Current supported same-process module subset is not full C++ module
self-bootstrap and does not establish any externally supplied BMI proof.
