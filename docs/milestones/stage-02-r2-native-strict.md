# S02-r2 bounded Native Strict gate (draft)

This stage moves the enforced, bounded Native scalar scope into its own unique
current dependency; the remaining wide Strict policy, standard library, ABI,
and proofs retain their own open tasks. CXCfronted is the self-developed Native frontend of the CXC driver. The Native driver performs the actual
AST construction, typed semantic analysis and lowering. It does not invoke
the hosted compiler or use hosted checker sidecars as proof.

The public command is `cxc --backend=native --strict -c SOURCE -o OBJECT
--safety-report=REPORT` or `-fsyntax-only` for one Linux x86-64 CPU C++ source.
The source and typed operation admission is closed; unclassified syntax,
types, reference origins, calls or effects reject. The existing pre-optimizer
LowIR scalar-slot partition analysis computes may-uninitialized reads across
actual CFG paths. Partition graph work is bounded before materialization at at most one million instruction-partition nodes per TU, with existing bounded fixed-point iteration. A diagnostic is CXN1003; missing coverage, incomplete
dataflow or mismatch in checked/lowered function count is CXN0001. Every
function must complete this gate before object generation, even at -O0.
Syntax-only mode does the same lowering/analysis, not only parsing. The actual compiler-injected prelude is identified by physical source inclusion ids, not by spoofable presumed file names. User #line "<built-in>" does not bypass the source rules. Compiler
semantic or parse errors already reject and need not produce safety sidecars.
All outputs are withheld on failed safety admission; diagnostic reports are
independent atomic artifacts, not a substitute for real execution.

Independent report JSONL announces mode 1, backend native, frontend CXCfronted, scope
native-scalar-scope-v1 and fullStrict=false. Summary functions,
initializedFunctions and initializationPartitions count actual work.
The `accepted` field cannot be true with missing function coverage or any
diagnostic. Abort rather than replace input, selected headers, primary object
or compile-facts output with the report. Verified, portable, unsupported
target/device, external object/assembly and Strict link actions cannot claim
this scope. Link already checked objects using the ordinary Native internal
linker; that does not certify opaque external objects. Strict lowering
does not silently initialize automatic variables or assume unsupported
features. Unknown/future source operations are explicitly rejected.

Tests prepared before build: direct report tests, independent
native_strict_driver_gate_cli.py (actual Native ELF, native internal link,
run42, branch CFG negative no execution, collision/mode errors and preserved
output), and the separately owned typed scope/namespace fixtures. This
contract does not imply support for all user containers or the genuine
standard library; the original Core API requires actual Native dependencies.
The existing Hosted PMR results are separate observations.

Actual dedicated driver gate: successful exact native source build, independent
report unit pass; CXCfronted strict scalar actual ELF + built-in cxclinker +
execution exit42. Branch possible-uninitialized CXN1003 at 1:52, actual
user #line spoof CXN0001, exact selected-header and source output collision
refusals, seven wrong-mode/opaque input failures; rejected artifacts were
not executed, and the previous object stayed unchanged. Plan and report
identify CXCfronted. The first actual run failed at compiler-owned builtins;
the correction used their genuine physical source range and recompiled,
preserving the original failure. Independent same-TU namespace gate 3/3
also ran true Native ELF + internal linker/exit42, CXN1003 at 6:12, aggregate
unknown rejected without object. Direct typed scope unit 13/13 and its
independent actual CLI both passed their precise safe/rejection contracts:
four genuine CX2004 escape negatives, other unknown cases rejected; readonly
reference is still explicitly unsupported at LowIR source 4:5 in this
verified build, although the ordinary Native program executes. Thinkbook
ran the same built binary, genuine Native scalar positive and local escape
negative, with actual exec evidence no cc1plus.

The remaining actual StaticVec compile-facts observation shows 76 lowered
function bodies, all with computed CFG; 55 unsupported local initialization
functions, 21 unsupported live-alias functions, 7 unsupported native local
lifetime functions. In main, all three are unsupported, including actual
source line 8:12 derived address. This is dependency discovery, not a
proof of unsafe code or successful aggregate Strict. Full public Core
and product ownership remain open.
