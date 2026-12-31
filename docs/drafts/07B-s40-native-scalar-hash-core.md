# S40 finite Native LP64 scalar hash prerequisite

The actual nlohmann vendor hash implementation directly uses bool
(line 6371 and 6396), number_integer_t (6377, default int64), number-
unsigned_t (6383, default uint64) and uint8_t (6401, binary bytes).
It also independently needs string and floating hashing, not supplied
by this step. The actual missing <functional> header and complete
dual Native Strict bootstrap remain distinct unresolved requirements.

This owned scalar_hash_core.hpp supplies exactly four typed class
specializations, bool, Native exact int64_t/uint64_t and uint8_t,
with the real installed SDK cstdint and cstddef types. The result is
an actual 64-bit unsigned size_t in the declared LP64 profile.
The deterministic noncryptographic mapping is the language-defined
conversion to size_t: a signed negative maps modulo 2^64, other
represented supported values preserve their numeric value. No signed
overflow, arithmetic mixing, heap, host library, random seed, general
hash contract, cryptographic or collision-resistance promise is
introduced. The unimplemented primary template makes other types
unavailable. This is not a std::hash façade nor string/double hashing.

The actual focused positive Native translation unit checks nine
compile-time type/value assertions and thirteen runtime check groups,
including all 256 possible uint8_t values, false/true, signed min/max
and negative conversions, zero and one, unsigned max/high-bit and
adjacent value, plus deterministic repeat across two actual
instances; 272 runtime hash evaluations checked by the target.
The fixture uses actual installed SDK types and the actual new owned
source prerequisite; typed/dependency facts and real internal link
must validate the actual Native object and image, whose executable
must return 42. Unsupported double and unrelated text-view object
instantiations must genuinely fail compilation/no object. The exact
positive source under Strict must retain actual refusal of the
unsupported generic/64-bit body scope. Prior functional/header
results remain unchanged; no profile or standard-facing header is
changed and no complete vendor support follows. Results are recorded
after the actual process-audited gate.

## Actual focused result

The first exact six-action gate passed (1.983537698 s outer /
1.909256094 s inner). Actual ordinary Native compile took
0.449574757 s, emitted 2,728 object bytes, and retained
449 typed walk nodes, 670 type requests/48 type rows, 128 entity
requests/81 entity rows, 76 declarations, 175 expressions,
162 conversions, 21 direct calls, zero instantiated template
entities (explicit concrete specializations), and seven real
header dependencies. Physical dependency facts recorded 14,798
input bytes, eight identities and 14 include probes. Actual
internal link (0.179012881 s) validated two objects, one SDK
archive (two decoded/zero selected members), ten sections, 15
symbols and 27 relocations, producing an 8,192-byte image.
The actual target returned 42 (0.013249032 s), checking nine
compile-time assertions, thirteen runtime groups, every one of
the 256 byte values and 272 runtime hash evaluations, with the
expected signed/unsigned endpoints and deterministic repeat.

The unchanged positive file under Strict exited 1
(0.699031599 s), with 64 complete CXN0001 diagnostics, zero
omitted and no object. Both actual unsupported-type controls
exited 1 without objects: double 0.222621982 s with complete
single semantic "variable of incomplete type" at source 4:33,
written token range 4:33–36, and the unrelated TextView object
0.222507391 s at source 5:35, written token range 5:35–38.
All six actions had exactly one observed actual execve, no
alternate compiler/linker or connect, and no repeated action.
These are four concrete ordinary Native LP64 mappings, not a
generic hash, floating/string support, installed functional
header or full Strict product proof.
