# Actual CFG by-value block edges (S40 G1)

CP18 original opt/cfg_cleanup.cpp crossed min/max but next original
actual Strict compile refused 822:22..24 undeclared std at
edges.push_back(std::make_pair(d,b)), 3.669936356 s, no object/link.
The actual edge vector owns pair<uint32_t,uint32_t>; both BlockId
arguments are existing scalar lvalues and the old make_pair would
decay to copied values. Existing selected pair aggregate already
holds these fields. A narrow owned cfg_block_edge helper now returns
that actual value via aggregate initialization, no references,
decay surprises, general std::make_pair claim or other utility
expansion. The existing call site changes only that expression.

The real direct fixture checks type, two unsigned endpoint value
snapshots after source mutation, actual selected vector of eight
owned edges with stable order/duplicate edge, exact existing
CSR consumer loops first[9], indegree[8], fill and next[8].
Actual direct ordinary compile with physical helper dependency,
real internal link and target42, physical owner allocation/release,
same-source Strict refusal preserved. No product rebuild or
previous heap/range witness repetition. Original-source next
frontier after exact matching dependency wave remains separate.

First actual ordinary fixture refused before object at line7:15:
selected type_traits does not provide is_same_v (template-id does
not name a function template). Its genuine selected is_same class
trait is present. Fixture-only correction uses is_same<decltype(...),
Edge>::value with the identical type assertion, no change to real
production helper, inputs, or semantics. Retain precise first raw,
one necessary corrected actual direct attempt.

Actual corrected direct PASS4/4 first 3.287884222 s inner:
ordinary1.225197502 s, internal link0.876387477 s,
target0.053049609 s actual42, Strict1.054606913 s actual1.
Actual object54672 B, 34 physical inputs130975 B including exact
production cfg_block_edge helper, validated36864-byte ELF/10 link
objects/1308 relocations/22 decoded archive members7 selected,
memory and stdexcept actual1/1 respectively. Actual asserted two
value snapshots and ten edge-helper calls, 8 real CSR edges with
duplicate, exact first9/indegree8/next8 fields. Physical six owner
maps and six releases, no unmatched arena or allocation leak,
zero ambient output. Actual same-source Strict refused its selected
type_traits template boundary (first type_traits_core.hpp8:19
CXN0001), no object. No claim of full original CFG or G1 acceptance.
First spelling refusal remains in separate real raw.
