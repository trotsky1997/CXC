# S40 G1 actual preprocessing arithmetic producer and direct API closure

CP44 matching selected runtime (declval-array-constructible); actual original
inventory row preprocess/expr/pp_arithmetic, flags[], source 5864 B, one ordinary
Native compile-only, rc0 0.290362366 s. Raw pp-arithmetic-original-cp44:
object 4632 B, typed 163601 B, dependencies 2793 B, diagnostic 373 B,
stdout/stderr 0, complete accepted zero diagnostics. Actual typed lowering 11
functions/134 blocks/632 instructions/12 symbols; 751 walked nodes, 56
declarations/489 expressions/390 conversions/34 direct calls, zero template
instances/imported entities. Actual dependency identities 5, 14866 B, 8 probes
(source, real pp_arithmetic.h, matching selected cstdint/stdint.h/limits.h);
readelf identifies three real strong FUNC public APIs and no nonempty undefined
symbols. No producer link, target, or Strict claim in this first action.

The actual controlling-expression consumer calls precedence and unary/binary
operators in controlling_expression.cpp (411/413, 496/504); Make source set
ppexpr includes both real producers. The existing pp_integer_representation
fixture tests phase-4 signed/unsigned candidates and signed arithmetic, but
running it via historical CXC would not prove this new object. The direct
consumer uses only the original header and the retained physical producer,
checks the complete 22-operator precedence table, 7 unary and 35 binary results
including checked signed overflow, invalid division, negative/large shifts,
signed remainder, mixed conversion, unsigned wrapping, relation/bitwise/logical
results; failed bits are deliberately not inspected. It uses actual ordinary
record-by-value/reference ABI and no alternative arithmetic implementation.
No full preprocessor/hosted fallback/Strict/GPU or Native self-generation claim.

Pending gate: actual compile of the direct consumer, internal native link to
the retained producer only, target exit42. Typed direct API identities,
physical strong/undefined symbols, selected input dependency provenance, actual
link validation and one exec per process must pass. No producer recompile.

Actual final direct API gate PASS 3/3, elapsed 1.876793095 s (raw
pp-arithmetic-api-cp44-same-line). Prior observer-only refusal
pp-arithmetic-api-cp44 preserved: readelf's unnamed UND symbol index0
was followed by a newline and another symbol row, and the initial regex
incorrectly crossed that newline. The actual retained readelf has no
named UND; corrected same-line observer only, no actual earlier child.

Actual new consumer compilation 0.638098080 s, 10112 B, ordinary Native,
zero diagnostic, 889 walked nodes/45 declarations/772 expressions/
623 conversions/66 direct calls, 5 input identities 13567 B/8 probes.
Typed direct API entity IDs 34/35/36, direct written call sites 22/1/1
(the unary/binary test helpers invoke producer for each test case).
Actual cross-TU physical UND entries match all three retained strong FUNC
definitions. Original producer 4632 B retained without recompilation.
Internal Native link 1.145166055 s, validated actual 3 objects (2 explicit
+ genuine core startup), 174 relocations, 13 selected SDK archive inputs
29 members decoded but zero selected, 16384 B executable. Actual native
target exit 42 in 0.020888816 s, stdout/stderr empty; all 22 precedence,
7 unary and 35 binary checks succeed, no foreign process/network execution
in the traced compile/link/target actions. No provider recompilation.
Ordinary API capability and ABI only; not full preprocessing, Strict or
self-bootstrap acceptance. Formal S40 remains open.
