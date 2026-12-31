# S40 G1 actual LowIR postdominator source frontier

CP31 independent representative of the original compiler analysis/backend
dependency family, not a synthetic test or GPU execution. Exact prior
CP30 source inventory row `gpu_compile/lowir_postdominators`, original
`dev/src/gpu_compile/lowir_postdominators.cpp` 9264 B, empty per-action
flags. One actual matching CP30 selected SDK Native Linux x64 CPU
C++23 Strict compile-only, actual common flags and original cwd, actual
diagnostic/safety/dependency output paths retained. The preprocessor
refused line6:2 missing `<deque>` in2.707765430 s (rc1), no object/link/
target and no GPU. Raw
`/evidence/S40/receipts/cxc-required-lowir-postdominators-cp30`.
This is different from previously observed outer entry char traits,
source sema, lex, object writer, inner entry and CFG cleanup frontiers.

Read-only exact source shows two FIFO worklists: forward reachable
from entry at original lines87–99 and reverse exit reachability at
105–123. Both mark a node before pushing, so each traversal enqueues each
of n validated nodes at most once; the original order is FIFO. A future
scoped alternative can reuse one bounded existing vector of uint32 ids,
reserve n, an increasing head cursor and clear for the second traversal,
without an erase/pop-front shift or a generic std::deque facade.
It must retain actual adjacency ordering, reachability/nonterminating/
exit statuses, matrix computation and physical work/unit evidence.
No alternative code or successful compilation is asserted here.
