# CFG scalar layout value comparison (S40 G1)

CP19 actual original opt/cfg_cleanup.cpp crossed make_pair and
next failed at written layout != body.layout (919:21),
actual3.803315422 s, invalid comparison operands, no object/link.
Both are owned vector<BlockId>, where block IDs are unsigned
32-bit scalars; original standard vector inequality is a value
sequence comparison, not owner identity.

The precise owned cfg_layout_changed helper compares sizes then
scans only until the first different scalar, using the actual
existing selected vector operations. The production call replaces
only the comparison expression; existing layout swap and Boolean
return stay untouched. Compile-time Observe=false removes the
optional instrumentation from the actual normal path. The helper
does not widen std::vector equality generally or allocate/copy.

Actual finite fixture checks 13 conditions: empty and size mismatches
with zero comparisons, singleton equality, 1024 elements with
actual equal/first/middle/last mismatch counts 1024/1/512/1024,
restored equality, actual noninstrumented equality/self/mismatch
and original value swap behavior. Actual ordinary Native source
dependency, internal link/target42 and physical owner map/release;
same-source Strict refusal remains explicit. No product rebuild,
generic vector comparator claim or previous direct gates repeated.

Actual first direct PASS4/4, inner3.203905269 s:
ordinary1.335505788 s, link0.894128944 s, target0.042483448 s
rc42, same-source Strict0.864268464 s rc1. Exact production
helper dependency among 33 actual inputs127966 B, actual
object39920 B, validated32768 B ELF/10 objects/1232 relocations,
22 decoded archive members7 selected, memory/stdexcept each1/1.
Size/empty zero work, singleton1, actual probes1024/1/512/1024
and restored1024, default-value comparison/swap verified; four
real owner maps and four matching releases, no unmatched allocation.
Strict precisely refused selected char_traits_core.hpp12:1
CXN0001 class scope among real diagnostics, no object.
Raw native-cfg-layout-changed-direct, no full original acceptance.
