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
