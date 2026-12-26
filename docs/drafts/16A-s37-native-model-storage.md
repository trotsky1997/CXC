# S37 actual Native bounded Model storage, existing compiler

The actual new public ModelIndexStorage alias (int[64]), used by the
ordinary bounded model arena's index structure, can be checked as a
direct local fixed-array representation under the existing released
Native Strict S31/S32 typed, physical and initialization rules.
No additional CXC production change or new safety scope. The positive
source includes the real public model storage header, initializes two
actual 64-cell index arrays, writes and reads representative endpoints,
and requires 128 exact physical regions, 130 physical stores and 4
loads, 6 source bounds checks, valid LowIR/machine/object/ABI and an
actual internal Native linked program returning 42.

Negative controls use the same public alias: signed lower and upper
literal out-of-bounds definite CX3001; runtime unknown index CX3003;
incomplete explicit initialization CXN0001; reference escape CX2004.
The actual ordinary model's private 512-byte text pool is outside the
current smaller Strict fixed byte-array bound; a direct same-type
512-element full initialization witness must be refused CXN0001.
None may publish an object. This does not assert general dynamic model
invariants, JSON parser, schema evaluator, or generic heap/type proof.
Actual ordinary Native algorithm and transaction tests are measured
independently by CX owners, not converted into a fake Strict proof.

Actual first-candidate observations follow.

## Actual first-candidate observations

The unchanged released S36 Native compiler and existing installed SDK
in dedicated wslc passed all nine exact S37 invocations first time
(1.069498686 s outer), no CXC production build or new SDK.
Positive source included the actual public ModelIndexStorage alias:
1 alias identity, 2 layout/lifetime checks, 6 bounds checks,
4 checked reads, 2 checked writes, 128 exact physical regions,
4 physical loads and 130 stores (128 initializers + 2 mutations).
Actual source expressions 153, type checks 1311 and conversion
checks 149; CFG nodes 580, edges 578, work 967, instructions 289;
machine instructions 148/code 1266 bytes/11 relocation checks.
Actual LowIR, machine, object and ABI all verified accepted.
Compiler 144155477 ns, real 3304-byte object; actual internal
link 123457765 ns, two objects, 10 relocations, text 1447 bytes
and 4096-byte executable. Genuine target exit42 in 8144735 ns.

Six negative cases actually returned rc1, publishing no object:
upper 4:10 and lower 4:3 CX3001 (definite); dynamic 4:10
CX3003 (unsupported); partial 3:3 CXN0001 (unsupported);
local element reference escape 4:10 CX2004 (definite);
full 512-cell byte extent 3:3 CXN0001 (unsupported). Actual
negative times respectively 76993761, 84636778, 82557212,
76066721, 78379125 and 76036673 ns. These are direct existing
typed and physical bounds/lifetime proofs, not a claim that
the ordinary dynamic Model/JSON/schema algorithms are Strict.
