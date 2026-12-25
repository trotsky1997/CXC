# S03: Native PA6 canonical type identity and bounded lookup

This independent PA6 test uses the actual Native `cxc emit types --stats`
producer, not a type-spelling simulator, Hosted compiler, or PA7 semantic
conversion test. The generated fixed type set has 512 groups of three
compatible redeclaration pairs: namespace/class alias-qualified const pointer,
collapsed lvalue-reference alias, and cv-qualified array alias. The semantic
dump must preserve both declarations of every same-named object with the
canonical type. Compatible declaration matching observes actual canonical
identity rather than string similarity alone, and the independent actual
interned type-table size is bounded by 128 entries despite 1536 pairs.
Distinct `char` and `signed char` are different even on a one-byte target:
a conflicting redeclaration must be rejected at its declarator.

This exercises the existing PA6 alias-qualified class lookup,
equivalent aliases, and compatible extern array alias examples.
C++23 [dcl.typedef](https://timsong-cpp.github.io/cppwp/n4950/dcl.typedef),
[dcl.ref](https://timsong-cpp.github.io/cppwp/n4950/dcl.ref), and
[dcl.array](https://timsong-cpp.github.io/cppwp/n4950/dcl.array) provide
the type-formation rules. No class values, reference-binding expressions,
pointer dereferences, overload selection, conversions, or runtime code
are evaluated by this workload.

The actual second source contains 256 namespace scopes and a transitive
using-directive chain. It resolves the root type before a late namespace
reopening introduces a cycle, resolves it again after the cycle, and then
observes the newly introduced local type shadowing. This tests source-order
lookup, not just a sorted text list of declarations. A third source adds an
unknown type through the same cyclic graph; it must diagnostically reject
the real source coordinate, rather than treating a type-like spelling as
a real type or looping/crashing. C++23
[namespace.udir](https://timsong-cpp.github.io/cppwp/n4950/namespace.udir)
and [basic.lookup.qual](https://timsong-cpp.github.io/cppwp/n4950/basic.lookup.qual)
describe transitive visibility and qualifier search.

Each test runs under an explicit 2 MiB stack limit on its own child process.
Real telemetry records tokens, scopes, bindings, entities, canonical pool
entries, name-table entries, lookup calls, member-cache entries and
semantic arena bytes. The actual production intern counters count requests,
hits and inspected table slots: requests = hits + type pool entries;
the workload must show at least 1533 real reuse hits. Real name-find
counters distinguish calls, no-probe fast misses and inspected slots.
The actual namespace-visit counter records newly accepted scope visits
during lookup traversal, so the two valid cyclic-graph queries must observe
at least 512 and at most 2560 such visits across the workload. These
conservative, input-derived work bounds concern fixed actual workloads,
not wall-clock timing or unrelated baseline comparison. They do not claim
a universal worst-case complexity or unrelated compiler performance.

The two bad declarations must not publish a new type dump; this checks
the real new atomic type producer on the actual semantic errors above,
without duplicating its independent input/output alias transaction suite.

Reproduce using the exact S03 Native compiler:

```sh
python3 dev/tests/native_s03_type_lookup_trace_cli.py \
  --compiler /path/to/cxc --strace "$(command -v strace)" \
  --audit-log /path/to/type-lookup-exec.log
```

An explicit `--without-process-audit` run collects actual PA6 results
when environment ptrace is denied. That mode is not a process audit; the
permitted WSL strace run must observe actual process execution before
claiming no foreign frontend was attempted. Negative inputs only go through
type analysis; never execute bad source.

The exact cloud S03 Native candidate completed the independent runner
with exit 0. All 1536 compatible declaration pairs were emitted in
their exact canonical types. Real operation receipts:

| Counter | Equivalent declarations | Cyclic namespace graph |
| --- | ---: | ---: |
| Source tokens | 20536 | 2084 |
| Scopes | 3 | 258 |
| Bindings | 3100 | 536 |
| Entities | 1566 | 282 |
| Canonical types | 44 | 38 |
| Type intern requests | 3632 | 41 |
| Type intern hits | 3588 | 3 |
| Type intern probes | 3637 | 44 |
| Name lookup calls | 7171 | 263 |
| Name find calls | 10255 | 1812 |
| Name find fast misses | 56 | 1337 |
| Name find probes | 10862 | 517 |
| Actual namespace visits | 3072 | 1536 |
| Semantic arena bytes | 524288 | 131072 |

For this generated equivalent-type workload the table interned 44
entries while answering 3632 requests, with 3588 hits and only five
additional probed slots over requests. In the cyclic graph, 1337
name finds avoided table probing and the 475 remaining finds inspected
517 slots. These direct operation measurements satisfy the defined
input-derived bounds; they are not a benchmark or a claim that a future
workload will behave identically. The 1536 aggregate scope visits are
observed actual traversal events, not an attribution to individual
queries. No efficiency-bound failure required a speculative optimization.

The unknown-name diagnostic was exactly unknown.cpp:261:3 (undeclared name)
and the incompatible char/signed-char declaration diagnostic was
mismatch.cpp:2:20 (conflicting declaration of a variable). Both produced
no new type dump. The valid before-cycle/after-cycle/shadow type facts
all matched. The cloud process audit was explicitly not observed; the
separate permitted WSL process audit is still needed before claiming
a no-foreign-exec observation. This is only S03 PA6 scope; no S04+ claims.
