# S40: actual selected any_of and driver sysroot query

Actual original CXC CP18 crossed the base64 identity correction
and reached dev/cxc.cpp:541:24–26, undeclared std::any_of.
Actual 7.298551026 s compile / 9.215540552 s outer, no accepted
object. The real input range is its existing vector<string>
request.rest. The exact predicate detects explicit --sysroot,
--sysroot= prefix or -isysroot prefix in the relocation branch.
Other actual required compiler sources use any_of too, including
the optimizer, semantic analyzer and SDK validation.

Primary reference C++23 N4950 [alg.any.of]
https://timsong-cpp.github.io/cppwp/n4950/alg.any.of and current
https://eel.is/c++draft/alg.any.of: result true if any actual
predicate application on the range is true, otherwise false,
at most the number of input elements predicate applications.
The existing finite owning SDK algorithm kernel provides exactly
that scalar iterator traversal, starts at first, checks last
before dereference, stops at the first satisfying element,
no extra pass, allocation, mutation, execution policy, ranges
facade or host fallback. Valid readable input range and callable
predicate are the same preconditions as the existing find_if,
all_of and none_of implementations; no arbitrary iterator
lifetime Strict claim.

The actual driver predicate is extracted unchanged into a narrow
production query that includes its required selected algorithm;
the existing begins string prefix comparison remains the actual
same implementation, shared by that query and current driver
callers. This is not a change to CLI options, sysroot selection
or fallback semantics.

The direct ordinary Native fixture tests empty, first, middle,
last and absent through an actual instrumented minimal single-pass
input cursor, validating exact 14 predicate calls / 14 reads /
11 increments / 16 end comparisons, and a separate raw array
pointer with actual three predicate applications. The actual
driver helper is called on real vector<string> arguments for
six cases, preserving the no-match owner extent and address,
including empty and near-miss options and all three exact
positive spelling forms. Physical typed/dependency facts,
native internal link/target42 and owner trace; same-source
Strict refusal is required, not falsely accepted. Direct overlay
only exact two changed algorithm source headers, installed mode
later requires both selected physical identities and performs only
positive actions (direct previous Strict retained).
No broad old algorithm rerun or full product/Strict claim.

Actual direct first pass 4/4, outer 4.896367729 s / inner
4.814638055 s. Ordinary compile 1.715385765 s, actual internal
link 942.817064 ms, target42 125.966469 ms. Exact eight groups,
five counted input cases with 14 predicates / 14 reads /
11 increments / 16 comparisons, three raw-pointer predicate
applications and six actual production argument queries. Typed
5,944 walk nodes, 6,737 type requests / 414 rows, 1,856 entity
requests / 880 rows, 299 direct calls, 13 template instances.
Dependency facts 130,272 bytes / 32 input identities / 290 probes.
56,496-byte object, 36,864-byte image, 10 objects, 10 archives
(22 decoded / seven selected), 1,405 relocations. 31 maps and
31 releases. Same-source Strict actual refusal 1.889332646 s,
64 complete diagnostics (first CXN0001 selected type_traits_core.hpp
8:19), no object. Exactly one actual expected executable each
action; raw /evidence/S40/receipts/any-of. No duplicate direct tests.
Matching installed header gate uses existing two physical
algorithm paths, no new component or archive.

Matching CP19 installed narrow gate passed first 3/3, outer
2.726049001 s / inner 2.658915689 s, actual compile
1.558388774 s, internal link 980.460159 ms, target42
42.790791 ms. Same target assertion/work groups, 31 actual
owner mappings / 31 releases; typed 5,947 walk nodes,
6,737 type requests / 414 rows, 1,856 entity requests /
880 rows, 299 direct calls, 13 templates. Dependency
130,512 bytes / 33 identities / 256 probes (34 fewer than
direct overlay), same 56,496 object / 36,864 image bytes,
1,405 relocations. Exact existing selected algorithm header
identities, no source overlay or repeated same-source Strict
negative. Raw /evidence/S40/receipts/any-of-installed.
Full original product frontier remains separately measured.


Actual CP19 original entry crossed written any_of predicate and
reached dev/cxc.cpp542:57..60 undeclared R_OK in real access
sysroot predicate. One actual original compile7.914044772 s,
outer9.869107109 s, rc1/no object/link; inventory709/14064484 B.
Raw /evidence/S40/receipts/cxc-full-selected-g1-cp19-alias-compare-transaction.
No native generation.
