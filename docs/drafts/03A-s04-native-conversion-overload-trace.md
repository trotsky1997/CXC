# S04: Native procedural standard conversion and overload work

The independent PA7 runner uses the actual Native
`cxc emit semantics --stats` producer. Inspired by the existing PA7
100-overload-ranking and 100-overload-exact fixtures, it constructs one
finite non-template set: eight homogeneous two-argument arithmetic
overloads and 24 distinct mixed pairs, plus two wrong-arity candidates.
Each of the 128 repeated groups has ten calls using identical typed
arguments in each position. Exact matches and promotions must select
the concrete homogeneous signatures; `short` promotes to `int` and
`float` promotes to `double`. The runner checks each actual selected
callee and both source argument types in the semantic dump, not name
counts or a guessed rank.

C++23 [over.ics.rank](https://timsong-cpp.github.io/cppwp/n4950/over.ics.rank),
[over.match.best](https://timsong-cpp.github.io/cppwp/n4950/over.match.best),
and [conv](https://timsong-cpp.github.io/cppwp/n4950/conv) describe the
ordered standard sequences and better-candidate rule. In this fixed
workload the actual producer must resolve 1280 calls, encounter 43520
candidates, retain 40960 viable candidates, and classify 81920 argument
sequences. The arity-incompatible candidates never trigger argument
classification. The actual best-candidate/confirmation algorithm needs
at most 79360 candidate comparisons and 158720 per-argument comparisons
for these unique winners, independent of wall-clock time. The recorded
selected conversions must remain bounded by the actual number of
arguments; candidate classification is not the same as application.
The new production conversion interning counters independently observe
requests, reused records, actual hash table slot probes, distinct canonical
records and any rehash work. The fixed ten source/target pairs must keep
at most 32 records, show at least 2528 reuse hits, and require no rehash at
the real table's initial capacity. Requests equal hits plus newly retained
records; the probe limit is a conservative bound for this fixed low-load
table, not a timing baseline. Each compiler child runs under a 2 MiB stack
limit. No runtime arithmetic,
class conversions, templates, or unrelated optimization claim is made.

The independent ambiguity fixture has one better sequence on each side,
so no candidate dominates both arguments. The no-viable fixture supplies
prvalues to non-const lvalue reference parameters, contrary to
[dcl.init.ref](https://timsong-cpp.github.io/cppwp/n4950/dcl.init.ref).
Each must reject the exact call position and publish no new semantic
dump. Real accumulated producer counters must show two viable ambiguity
candidates, four attempts and bounded ranking; for the nonviable pair they
must show both candidates, only two attempted sequences (stop after each
first failing argument), zero viability and zero ranking. Neither failure
may retain a canonical applied conversion record. No negative source is
executed.

Ordinary PA7 semantics alone do not prove Strict safety. A separate
actual two-argument `int,bool` overload wins over `unsigned,int` through
the admitted bool-to-int promotion and exact bool sequence. It must
compile using the actual Native `--strict` gate, produce an ELF object,
link internally using cxclinker, and return 42 on execution. The
current Strict proof's separate unproved-conversion rejections are
owned by its safety fixture; this runner does not claim broad Strict
coverage of short/long/float or reference argument binding.

Run after building the exact S04 Native compiler:

```sh
python3 dev/tests/native_s04_conversion_overload_trace_cli.py \
  --compiler /path/to/cxc --strace "$(command -v strace)" \
  --audit-log /path/to/conversion-overload-exec.log
```

Explicit `--without-process-audit` runs the actual Native semantic,
resource, safety and internal-link checks without falsely claiming
exec tracing when cloud ptrace is denied. A permitted WSL audit is a
separate observation of the actual compiler invocations.

The final exact cloud S04 candidate passed the actual independent runner
with exit 0. Every one of 1280 selected callees and argument pairs matched
the expected ordinary PA7 topology. Actual operation receipts:

| Counter | Ranking workload | Ambiguous call | Nonviable call |
| --- | ---: | ---: | ---: |
| Expressions | 5120 | 3 | 3 |
| Applied conversions | 2560 | 0 | 0 |
| Resolutions | 1280 | 1 | 1 |
| Visited candidates | 43520 | 2 | 2 |
| Viable candidates | 40960 | 2 | 0 |
| Argument conversion sequence attempts | 81920 | 4 | 2 |
| Candidate comparisons | 79360 | 2 | 0 |
| Argument rank comparisons | 158720 | 4 | 0 |
| Conversion intern requests | 2560 | 0 | 0 |
| Conversion intern reuse hits | 2550 | 0 | 0 |
| Conversion intern slot probes | 2560 | 0 | 0 |
| Distinct conversion records | 10 | 0 | 0 |
| Rehash slot probes | 0 | 0 | 0 |

The production resolver's observed work is consistent with its actual
two-pass linear best-candidate/confirmation algorithm for this fixed set.
The interner retained only ten selected conversion records across 2560
requests (2550 hits, no rehash). The first actual workload observed
3328 inspected slots, 768 collision probes above the 2560 requests. The
measured bottleneck led to a concrete source investigation: the original
conversion hash packed sequence rank and second-step kind in bits 8–15,
then combined pointer products and folded only by 29 bits. An initial
256-slot table indexes only low 8 bits. Exact and promotion sequences
to the same target/result therefore necessarily collided, regardless
of pointer address. The targeted change folds the missing high bits
into the slot index, without changing conversion identity, candidate
selection or table capacity. The final exact rerun of this same necessary
workload observed 2560 slot inspections, one per request on this run,
removing all 768 observed extra probes (23.1% reduction in this counter).
All other operation counts, semantic decisions and Strict runtime/failure
outcomes remained unchanged. These are the actual diagnostic and
post-fix operation receipts, not a timing benchmark or a universal
performance guarantee; incidental collisions may still vary by pointer
address and other workload.

The actual ambiguous and no-viable calls rejected at
ambiguous.cpp:4:3 and nonviable.cpp:4:3 respectively; neither emitted a
semantic output, applied or retained a conversion, or executed an invalid
program. The real Strict-selected call produced an ELF object, linked
internally, and its executable returned 42. The cloud process-execution
audit was explicitly not observed; the permitted separate WSL strace
invocation remains the no-foreign-exec audit gate. This records the
actual measured candidate; relevant acceptance gates must be rerun if
it changes. No S05+ language or runtime functionality is claimed.
