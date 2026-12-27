# S40 G1 CP116: conditional normal caller scalar/control equivalence (draft)

Actual CP115 ordinary caller had 71 preopt instructions/48 temps and
48 single uses, actual CFG19/24 and actual physical caller212 bytes/
55 instructions. Existing CP115 only proved physical read/ABI
footprints, not compare/branch/return semantics. This follow-up
seals actual preopt numeric call/read IDs, real typed Eq/Ne compares,
literal widths/bits, tag polarity, actual branch destinations and
actual I32 return bits. Reuse prior normal/guard/ownership/memory/ABI
observations, actual cached SSA and CFG plus independent full actual
instruction coverage. No source strings or report JSON authority.

The physical decoder continues to require its complete original
footprint and unchanged generic decoder; additionally records actual
tag/test and compare read events, Eq/Ne branch target and fallthrough
byte offsets, exact signed immediate expansion, EAX return values
and failure return jumps to the exact shared epilogue. A bounded
conditional normal path checker compares ordered numeric event traces
and return bits across all 1024 abstract equality hypotheses.
Require all nodes covered and no path repetition, no invalid/extra
nodes. These are symbolic predicate hypotheses, not execution of
any target or claim about exceptional/uninitialized accesses.

Host synthetic source/physical two shapes +17 mutations, new
ordinary same-Program compile-only positive and two genuine
no-plan controls. No earlier target/Strict replay. Existing local
initialization unsupported, mayUnwind4, unknown declarations8 and
all exception/ABI/lifetime/Strict final boundaries remain unchanged.
No external ABI echo or actual runtime admission claim.
Actual matching gate completed.

Measured CP116: matching 4 CXX + link 48.668160188s, compiler
37338352B/stamps3; selected SDK38065474B in 2.703789543s.
Host 2 synthetic measured-family shapes +17 mutations against
configured object_file.o: compile/link3.829319134s image192200B,
target0 .038412938s. Actual ordinary group rc0 8.115710451s
ELF4592B/report152061B, sealed/observed true, failures null;
hypotheses1024, actual LowIR nodes71/physical decoded grouped
nodes33, predicates10, numeric call/read events14, returns5.
Actual prior physical footprint/frame/register/relocations and
normal handoff/effect observations retained. Genuine unguarded
rc0 2.220955243s ELF4264B/report81910B; wrong guard rc0
1.627464075s ELF4800B/report96843B, both no-control-seal and
all control counters zero, lexical zero. Raw
native-program-caller-control-unit and
native-expected-program-caller-control/observations.json.
No target execution, generic init/exception/ABI/lifetime/Strict
admission or final safety flag; abstract hypotheses only.
