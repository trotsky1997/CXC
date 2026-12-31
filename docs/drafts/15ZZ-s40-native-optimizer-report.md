# S40 G1 · LowIR optimizer time, counters and verify diagnostics

The real `optimize_program` samples the shared monotonic clock at the
same boundaries as the original steady clock. The program and function
passes, their budgets and their validation points stay unchanged.
The private `opt/optimizer_report.h` formats all 36 counters and the
duration in the original order. The maintenance build retains its locale
and stream formatting. Ordinary Native uses decimal integers and the
shared precision-six `PhaseMilliseconds` formatter. The telemetry-off
branch returns the original empty report. The header is shared by the
current translation unit and the isolated fixture while the production
module graph is still under development.

All verifier failures write the original line to the standard error
sink, including the pass and symbol, and flush before the fatal exit.
The dump-and-continue branches retain their original file writer.
Hosted builds retain `std::exit(3)`. Native requests process exit status
3 via the checked `cxcrt_exit` ABI from the selected stdio archive.

The kept-analysis check compares sizes before live 32-bit indices. The
context pool exchanges complete graph owners, including nested dominator
vectors, and exchanges the stamp together with its allocation. The fixture
checks equal, unequal and unequal-length input, a two-way graph exchange
and restoration of the original allocation identities.

## Shared simplification policy

The optimizer now passes one noncopyable `Simplifier` by reference
through the source-required wave, ordinary, once and late waves, query
sharing, private allocations, snapshot scalarization and specialization.
Its program, stats and optional work state are live lvalues owned by
the caller. Function-local runners finish before these owners leave
scope. Program vectors themselves are referenced, so growth during
specialization does not retain pointers to former elements. The O0 path
keeps the force-inline, debug, label, propagation and CFG checks. Higher
levels use the same `simplify_function` and budget counters as before.

The inline work stack receives the reverse layout order so its last item
is the next block to process. Slice summaries are still keyed by symbol
and parameter. Two levels of ordered maps make per-symbol invalidation
direct. Removing stale summaries keeps materialized copies available
and has no effect on other symbols.

## Verification

With a Linux x64 selected SDK and a fresh output directory run

```sh
python3 dev/tests/native_s40_optimizer_report_cli.py \
    --compiler "$SDK/bin/cxc" --directory "$WORK/optimizer-report" --entry
```

An optional `--runner` must preserve cwd, paths, file identities, target
status and both byte streams. The `--entry` option checks the complete
optimizer and the five consumers after the two executions per mode. The script leaves
the selected SDK untouched.

On the SDK1 candidate derived from CP238 in an offline Ubuntu 26.04
linux/amd64 container under translation on the Linux arm64 VM, both
ordinary Native C++23 fixtures compiled with complete, accepted, zero
diagnostic facts. Both linked with cxclinker. The telemetry-on object and
image were 119752 and 102808 bytes. Telemetry-off was 92976 and 90520
bytes. Each normal execution returned 42. With telemetry enabled the nine
reports matched 6265 bytes, including uint64 maxima, signed zero, decimal
ties, exponent transitions and binary64 extrema. With telemetry disabled
stdout was empty. Both fatal controls emitted exactly 258 stderr bytes
for the four verification messages and returned 3.

Linux arm64 GCC 15.2 in GNU C++23 mode also compiled the full
`opt/optimizer.cpp` in both configurations. A section-collected link of
the fixture and the production object exercised the public
`describe_stats` entry, with the same bytes and statuses. The original
and changed translation units both fail a separate GNU C++11 probe at
the existing `support/flat_map.h` C++14 requirement.

All six production translation units compiled in the same SDK1 run.
The checker requires five strong optimizer definitions including the
shared call operator. It takes the six exact undefined consumer symbols
from the optimizer ELF and requires a matching strong definition in each
assigned object. Each consumer object also has to demand the same call
operator. All six dependency and diagnostic reports were accepted and
complete with zero diagnostics.

| Production source in `dev/src/opt` | Object bytes |
| --- | ---: |
| optimizer.cpp | 353152 |
| inliner.cpp | 591512 |
| interprocedural.cpp | 435440 |
| private_allocations.cpp | 321064 |
| private_snapshots.cpp | 203528 |
| query_groups.cpp | 103224 |

For the hosted integration test, build the original lowiropt object
selection and link the fixture in place of the command's main function.
Run from the CXC root using a fresh directory.

```sh
set -eu
out=$(mktemp -d)
inputs=$(make -s -f - <<'MAKE'
include dev/frontend_source_sets.mk
show:
	@echo $(FRONTEND_OBJ_BASENAMES_lowiropt)
MAKE
)
set --
for unit in $inputs; do
    obj="$out/${unit##*/}.o"
    g++ -std=gnu++23 -O0 -Wall -fno-strict-aliasing -Idev/src -c "dev/src/$unit.cpp" -o "$obj"
    set -- "$@" "$obj"
done
g++ -std=gnu++23 -O0 -Idev/src dev/lowiropt.cpp "$@" -o "$out/lowiropt"
g++ -std=gnu++23 -O0 -Idev/src dev/tests/fixtures/native_optimizer_report/simplify.cpp "$@" -o "$out/simplify"
"$out/simplify"
```

The full 96-unit Linux arm64 GNU C++23 lowiropt build linked. The
fixture ran the real source-required inline wave, followed by independent
O1 through O3 optimizations. It checked the absence of both nested
forced calls, the survival of the no-inline call, instruction validation
and active inlining counters. A separate comparison to the original
optimizer ran every top-level `.t` under `pa33/tests/o0` through `o3` at
its directory's level with `--verify-passes --validate --stats`. Across
272 cases, the 271 successes had identical LowIR bytes, stdout and all
36 work counters. The malformed comparison fixture produced the same
prescribed failure and diagnostic. Timing and peak RSS were excluded.
No full Native lowiropt link, Strict or compiler generation was tested.

The third installed SDK also passed the complete six-object check and
the two telemetry modes. Both executables returned 42 in the normal case
and 3 for fatal verification, with all output bytes checked. Compiler
runner diagnostics were captured separately from the target's stderr.
An independent nested class-template and parameter-pack program produced
1,760-byte and 592-byte objects at O0 and O2 respectively. Both linked
with cxclinker and returned 42 under Linux x86-64.
