# S08 Native edition-specific semantics and bounded work (draft)

No full C++23/26/29 conformance claim. This independent fixture focuses on scalar C++23 decay-copy and alias-init scopes, C++26 deleted declarations with a reason, and explicit C++29 experimental named break/continue semantics. It neither certifies a class ABI nor admits general run-time loops into current Strict.

* C++23 actual `auto(x)` and `auto{x}` scalar decay yields prvalues of int, unsigned int, or bool across 1,536 written casts. Assert each emitted type and expression work bound. The scalar selection-alias check verifies local alias scope including else and enclosing-name restoration, and the immediate arm's exact compile-time result across explicitly selected C++23/26/29 editions. Reject older edition constructs and alias escape.
* C++26 deleted declaration with supplied reason: the ordinary overload set includes a deleted int function, but 512 unsigned uses select the legal unsigned overload. The reason is not accepted in C++23. A selected deleted int overload emits the actual supplied reason, no output. No invented feature macro.
* C++29 experimental named control transfer: 1,024 written jumps across 64 labelled lexical loops, ordinary semantic dump only. Count actual named target search work, not a Python approximation or elapsed proxy. Separate constant scalar values distinguish outer-target continue, inner/outer break, same-name shadow and labelled switch target. Reject C++26 named jump syntax, non-enclosing target, continue-to-switch and unsuitable inner shadow; no rejected input executed. Existing output preserved on the non-enclosing error.

The 8 MiB process stack cap and exact named-label depth/work boundary constrain the test input and make the producer's work observable. Monotonic timing is collected once per genuine invocation; semantic producer phase clocks are recorded on successful runs. If measured target resolution repeatedly rescans lexical labels, investigate the actual root and rerun the same fixture after a justified change, retaining both actual receipts. No unrelated baseline or extrapolated speedup claim.

```sh
python3 dev/tests/native_s08_edition_trace_cli.py --compiler /path/to/cxc --strace "$(command -v strace)" --audit-log /tmp/s08-exec.log
```

If ptrace is prohibited, use `--without-process-audit` instead; that run does not establish subprocess purity.

Primary specifications/proposals: WG21 [P0849R8](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p0849r8.html), [P2360R0](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p2360r0.html), [P2573R2](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p2573r2.html), [P3568R4](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3568r4.html). The named jump feature is experimental, and the proposal is not a claim of complete future-standard support.

Initial real-stage observation: the 1,536 decay casts produced 4,608 real typed expressions; all three explicit scope editions succeeded. The old-decay, old-alias and alias-escape diagnostics were exact. The initial C++26 reasoned-delete case stopped at an erroneous ordinary string rejection; that receipt is retained, pending correction. The separately executed unchanged named-target workload measured 1,024 successful requests, depth 64 and 130,048 inspected nodes (127 per request). Real elapsed 35.912347 ms; producer parse/analyze/print 25.581/3.95192/1.90132 ms. Correct scalar target-value and negative named cases also passed on the original compiler. This actual repeated lookup motivates a single successful-target cache invalidated on every active lexical-label push/pop, with jump-kind validation on every lookup. Final workload is identical; the gate now requires 127 candidate inspections, one cache miss and 1,023 successful lookup hits. Additional positive/negative shadow and cache-hit jump-kind cases ensure the optimization cannot accept a non-enclosing, unsuitable or stale target.

## Final exact-stage actual Native results

All 17 invocations passed: seven valid cases (decay, scope-23/26/29, reasoned-delete, named-jumps and named-target-values) and ten required refusals. Cloud ptrace was unavailable, so the output explicitly records no observed process audit.

- 1,536 scalar decay-copy nodes (512 of each actual result type), 4,608 expression observations; final real elapsed 24.938361 ms, parse/analyze/print 16.0435/1.58347/2.98176 ms.
- Scope check in C++23/26/29: each 28 expressions, 3 resolutions/viable candidates, 4 constant evaluations and 55 steps; final elapsed 4.033548/4.529410/4.239677 ms respectively. Old C++20 decay diagnostic at 1:21; old alias at 1:13; invalid escaped alias at 1:33.
- Real C++26 ordinary string reason now accepted. 512 uses select the exact unsigned overload, 1,024 candidates (including the reasoned-deleted int overload), one reason declaration, zero deleted uses. Actual elapsed 10.294811 ms; parse/analyze/print 4.81158/1.13199/1.13329 ms. C++23 rejects reason at 1:17; C++26 selected-deleted rejects at 3:18 with the supplied text, one actual reason use.
- Named target values: seven compatible resolved jumps, actual scope invalidation and precise scalar oracle (13, 11, 1); 57 expressions, 169 constant steps, 13 node probes. Actual elapsed 4.676571 ms. Old C++26 jump syntax rejects at 1:35. Non-enclosing at 3:15 preserves prior output. Continue-to-switch at 2:31 and invalid inner shadow at 2:49 reject without publication. The braced switch case primes a valid break and then rejects continue at 2:57 **on an actual cache hit**: 2 requests/1 hit/1 miss, 1 match/1 rejection, 3 inspected nodes. The earlier unbraced fixture caused a legitimate scope pop and two misses; its raw receipt is retained, not mistaken for a compiler defect.

### Observed efficiency improvement on the unchanged deep named workload

| Actual observation | Requests / compatible matches | Candidate node inspections | Cache hit / miss | Monotonic elapsed (ms) | Producer analysis (ms) |
|---|---:|---:|---:|---:|---:|
| Initial actual unoptimized | 1,024 / 1,024 | 130,048 | not instrumented | 35.912347 | 3.95192 |
| First actual optimized (other cache-test scope corrected afterward) | 1,024 / 1,024 | 127 | 1,023 / 1 | 35.296625 | 3.4129 |
| Final actual optimized exact passing runner | 1,024 / 1,024 | 127 | 1,023 / 1 | 32.465189 | 2.92976 |

Actual expression count remains 1,088 and semantic arena 524,288 bytes, depth 64 and zero rejections. This is a **99.9023% reduction in measured candidate inspections** for the repeated same-label workload. The two real optimized observations show elapsed reductions of 1.71% and 9.60%, analysis-clock reductions of 13.64% and 25.86% relative to the original observation. These are single observations from necessary regression runs, not a controlled benchmark or general build acceleration claim. Both optimized receipts and the initial actual independent named-workload receipt are preserved. The initial subset was intentionally run separately because the full first run stopped on the real C++26 parser failure; its final summary line does not certify the skipped C++23/C++26 cases. The final complete independent runner passed every invocation.

No full future edition compliance or general run-time Strict loop claim. Independent WSL audit remains separate.

