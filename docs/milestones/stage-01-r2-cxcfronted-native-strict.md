# S01-r2 CXCfronted native-first typed and strict-safe scalar closure (draft)

CXCfronted is CXC's self-developed Native C++ frontend; CXC is the public
driver. This exact S01-r2 source tree starts with the already released
milestone/0.1.0-m2-s01. The language/preprocessor PA1–4 original
contracts remain, with the smallest genuine native parser, semantic and
pre-optimization LowIR closure needed for a useful executable. Do not
advance ordinary aggregate/reference/union/SDK/BMI modules or claim full
C++ semantics. The earlier S02 and S02-r2 evidence stays historical and
is not a substitute for a fresh result on this exact source tree.

The public scoped mode is CXC native backend, --strict -c with one
Linux x86-64 CPU C++ source, a real object output and optional independent
--safety-report=FILE, or -fsyntax-only for the same typed and lowered proof.
The closed typed policy admits simple scoped integer/bool operations,
initializers, branch/return and direct actual resolved local function
definitions. No unsupported arithmetic, unknown external call, opaque
reference, global effects or unclassified syntax grants a proof. A
possible uninitialized local read is diagnosed CXN1003 using actual
source positions and the real native LowIR CFG may-uninitialized partition
analysis; unsupported coverage, wrong mode, unknown effects or incomplete
solver/lowered-function coverage reject. Both passes finish before
native object generation. Compiler-injected builtin declarations are
identified by physical source inclusion ids, not spoofable #line names.
The verified/portable, preprocess-only, arbitrary external objects,
unproved link and accelerator paths do not claim this scope.

The JSONL policy records CXCfronted/native, mode1, scope
native-scalar-scope-v1 and fullStrict=false. Summary counts actual
typed work, analyzed lowered functions and CFG initialization partitions.
An incomplete/no-work or diagnosed proof cannot report accepted=true.
Source/selected header/primary/report/facts output collisions reject.
The report is independently published via a sibling atomic output
transaction. Any optional -MD/-MMD dependency sidefile uses the actual
selected preprocessor headers, is deferred until both safety gates pass
and atomically published, and cannot overwrite source/header, primary,
report or facts. Dependency-only output is not proof; stdout sidefiles
are excluded. The earlier actual CX compile action required the same
legitimate -MD/-MF/-MT contract as the direct Native driver.
Initialization graph materialization is bounded before projection, with
the existing bounded fixed-point solver; no premature optimization.

Prepared tests before building: independent typed scalar unit/CLI;
native_strict_report_unit.cpp (actual report/transaction checks),
native_strict_driver_gate_cli.py (true Native ELF, internal CXC linker,
run42, exact branch-uninitialized negative preserving prior object,
#line spoof, path collisions, unsupported modes, CXCfronted metadata,
real CX-profile C++26 -MD/-MF/-MT header/source and actual failure
preservation/noncreation). Separate PA1–4 original runners remain
unchanged, and an independent resource/trace fixture and pure CX
consumer acceptance run with the same actual new compiler. The new
direct tests do not substitute a Hosted GNU frontend or execute any
rejected source.

Actual exact S01-r2 source results: all four original course tools were
built from the separately exported released S01 source and all unmodified
original oracles pass PA1 67/67, PA2 42/42, PA3 21/21 and PA4 125/125
(255/255). The final scope-only arithmetic increment did not change these
four sources or tools; they were not redundantly rerun.

The true new public CXCfronted driver built and linked successfully from
the same S01-r2 source. The Native independent report/transaction unit
passed (0). The final native_strict_driver_gate_cli.py actual run passed:
real Native strict scalar object, ELF, native CXC internal linker and
execution exit42; branch-uninitialized source CXN1003 at 1:52 while an
existing object remained intact; user #line builtin-name spoof rejected;
primary/report/source/header identities and wrong modes fail closed.
CXCfronted is the actual name in the version, canonical plan and safety
report. The actual C++26 native CX-profile invocation selected the real
macro header, emitted its real Make dependency file and an ELF object
after proof. Negative actual branch tests preserved existing dependency
and object files and did not create missing dependency output; selected
header and report collisions were rejected.

Final real direct typed unit 17/17 and independent public CLI 17/17:
five admitted Native Strict ELF/internal-linked programs executed,
including 41+1 with INT_MAX+0 also checked and program exit42. Typed
nonnegative signed-int literal addition is admitted only after actual
operand type/value and representable-width checks; there is no generic
numeric optimization or assumption. Twelve rejected sources never
published objects or ran. Nine exact grouped hazardous operation source
points (inc, dec, signed negation, division, remainder, both shifts,
multiply, signed INT_MAX+1) and a separate unsequenced assignment source
are rejected as unsupported CXN0001; actual straight-line and
branch-dependent initialization remain CXN1003. Readonly references
and general arithmetic remain unsupported in this stage.

Final exact Native-only preprocessing fixture group 3/3: six distinct
P1689 native requests and five output alias protections; actual physical
#line and quote/angle/absolute/macro selected header/depfile and genuine
native executable; raw macro spelling, decoy and actual dependency/
native executable. No GNU frontend was executed in that group, and
the module scan is not semantic module/BMI support.

The independent actual resource run measured 256 macro invocations,
2336 preprocessing tokens, conditional nesting 512; two real admitted
programs with include depth200 returned 42 and 17 via native internal
linker, and the 201st include, invalid expression and uninitialized use
each passed both fresh/preserved output rejection (six cases). The
cloud ptrace limitation was explicitly disclosed; the earlier same
S01-r2 candidate was actually audited on Thinkbook with 11 CXC execs
and zero foreign frontend/linker execs. The final artifact's pure CX
consumer and final audited resource rerun are separate joint-stage
evidence, not claimed completed by this compiler-only source patch.
