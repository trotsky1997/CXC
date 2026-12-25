# S07 Native constant evaluation: independent work and safety trace (draft)

Scope: integral scalar constexpr/consteval interpretation, local scalar mutation within an evaluation, successful pure-call memoization, and bounded rejection. No object ABI, general pointer evaluation, later language scope or hosted substitute.

The Native interpreter's memo is scoped to one evaluation. Its success key includes function identity and already converted scalar argument words. Cached results must still charge the logical step and call-depth budgets; argument evaluation and caller-state effects cannot be skipped. The actual independent trace exercises:

- 1,024 calls in one constexpr scalar loop, only four distinct converted integer argument keys, exact result 5,632 and printed int type.
- Overlapping recursion (Fibonacci 22 = 17,711), a same-key argument-effect pair, actual reference mutation, and immediate unsigned/bool constant values. Exact static assertions and typed alias output are the correctness oracle.
- Distinct-key recursive tree, actual 4,096-entry cache saturation, exact result 13,507,501, no silent omission after saturation.
- Cached recursion attempted beyond the depth limit, reduced configured logical step budget, division by zero after an earlier successful call, and runtime input to an immediate function; compile-only failures, fresh or existing semantic output transaction. No invalid source is executed.

Run after building this stage's actual compiler:

```sh
python3 dev/tests/native_s07_constexpr_trace_cli.py --compiler /path/to/cxc --strace "$(command -v strace)" --audit-log /tmp/s07-exec.log
```

On an environment that prohibits ptrace, explicitly replace both audit options with `--without-process-audit`; this is not evidence of subprocess purity.

Producer counters and monotonic elapsed time are recorded once per real invocation; successful phase clocks are captured. Work-count limits are correctness and bounded-resource contracts, not an unrelated benchmark. Wall-clock values are observed timings, not speedup claims.

References: [constant evaluation](https://eel.is/c++draft/expr.const), [immediate function context](https://eel.is/c++draft/expr.const.imm), [implementation quantities](https://eel.is/c++draft/implimits). The repository's historical `scripts/tests/test_constexpr_call_memo.py` documents the overlapping recursive, mutable argument and saturation cases; this independently runs the public Native semantic producer.

## Observed exact-stage Native results (Linux cloud)

Seven independent compiler invocations passed (three valid, four required failures). The source was compiled through the newly linked S07 CXC public semantic route, with no standard headers and an 8 MiB child stack. Cloud process auditing was explicitly disabled (ptrace unavailable), not inferred from the successful compiler results.

| Invocation | Real observations | Monotonic elapsed |
|---|---|---:|
| repeat | 1,024 memo requests, 1,020 hits, 4 builds, 1,025 body requests and 5 executions; 23,576 logical steps = 17,456 executed + 6,120 charged reuse; depth 2 | 12.253685 ms |
| memo | 47 memo requests, 21 hits, 26 builds; 50 body requests and 29 executions; 831,144 logical steps = 564 executed + 830,580 charged reuse; depth 22 | 5.053867 ms |
| saturation | 6,001 distinct requests and executions, 4,096 stored, 1,905 saturated, no hits; 90,014 executed/logical steps; depth 13 | 25.712345 ms |
| depth | cached hit refused on the requested deeper path; 501 admitted peak, 501 builds and one depth rejection, diagnostic depth.cpp:2:50; previous output unchanged | 11.028255 ms |
| steps | configured limit 100,000; 74,998 logical steps, 435 physical + 74,563 reused, one further hit refused and one rejection, diagnostic steps.cpp:1:48; no output | 3.989872 ms |
| invalid-arg | one earlier successful build, no reuse for distinct invalid argument; diagnostic invalid-arg.cpp:1:37; no output | 5.083371 ms |
| runtime-immediate | no body evaluation, diagnostic runtime-immediate.cpp:2:27; no output | 5.234686 ms |

Real producer parse/analyze/print clocks (milliseconds): repeat 2.41116/3.68275/0.043194; memo 0.865218/0.422239/0.060159; saturation 0.654144/21.4415/0.047951. The three successful semantic arenas were 16,384 bytes; observed peak RSS 7,964/7,976/8,568 KiB respectively. These are actual measurements, not benchmark baselines.

Interpretation: this run demonstrates physically avoided interpreter steps already supplied by the genuine memo mechanism while preserving logical safety charges. In the overlapping recursion/stateful case the executed-step count is fewer than 0.07% of the logical charge; this is not elapsed-time acceleration or a comparison with another compiler. The fully distinct tree does not pretend to reuse anything, and remains correct after saturation. The workload gives no evidence of redundant body execution warranting a speculative optimization. Class-object storage or broader constant evaluation is not certified by these scalar measurements.

Raw cloud result retained separately; independent Linux/WSL strace receipt is required for process purity.

