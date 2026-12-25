# S04: Native conversion sequences and procedural overload selection

The S04 implementation uses the existing CXCfronted semantic graph and canonical
types, and records actual overload work at producer call sites. The public
`cxc emit semantics --backend=native --stats` output reports candidates visited
by the resolver before viability, accepted candidate records, attempted
argument conversion sequences, comparisons between candidates and the actual
per-argument sequence comparator calls. These are per-translation-unit work
counters, not wall-time estimates. Interned conversion records separately report requests, hits, visited slots, new records and relocation probes during table growth. The resolver finds a tentative better
candidate and then verifies its dominance over all viable alternatives.
The scope is procedural conversion and overload selection only; template,
user-defined and full-language Strict analyses remain later stages.

The normal semantic dump uses staged sibling publication. Failure to analyze
any unit preserves an existing destination and leaves no newly published
partial dump; actual source/selected-header aliases (including hardlinks)
are rejected before publication. The separate editor-facts protocol is
unchanged.

The native Strict policy `native-conversion-scope-v1` retains prior lexical
borrow, initialization, integer arithmetic and typed-identity proof limits,
adds observed typed `conversionChecks` and `selectedCallChecks`, and continues
to declare `fullStrict:false`. Unsupported conversion paths fail closed.

Standards references: [over.match.best.general](https://eel.is/c++draft/over.match.best.general), [over.ics.rank](https://eel.is/c++draft/over.ics.rank), and [conv.integral](https://eel.is/c++draft/conv.integral). Exact match and promotion outrank
conversion, and a winning candidate must not have a worse argument conversion.
Strict admission is narrower than the language's ordinary conversions:
only the independently demonstrated safe scalar cases are in its proof domain.

## Measured efficiency finding

The first completed workload measured 2,560 intern requests, 2,550 reuse
hits, 10 distinct records, zero rehash probes and 3,328 lookup probes.
Inspection of the conversion key revealed a concrete cause: the initial
256-slot table used eight low index bits, while second-step and ranking
classification occupied bits 8–15 and were absent from the former final
fold. Identity and promotion records with the same first step and target/
result pointers therefore inevitably shared a slot. Folding those bits down, without modifying equality or ranking, removed
the observed additional 768 probes in the same 1,280-call workload:
2,560 probes for 2,560 requests (23.1% fewer), with 2,550 hits and ten
records unchanged. All 43,520 visited candidates, 40,960 viable records,
81,920 argument classifications, 79,360 candidate comparisons and
158,720 per-argument rank comparisons were identical; both the ambiguous
and nonviable cases reached their real source diagnostics without output. Pointer-derived
hash slots can still vary between processes; the work count is an actual
observation, not a promise of collision-free hashing.

## Actual standalone acceptance

- The original PA7 batch runner's 267 unchanged inputs/reference results
  passed 267/267 on the initial and final Native frontend. The runner
  reported actual batch comparisons directly; it did not leave per-fixture
  exit-status files.
- The final direct typed conversion/selection unit exercises four actual
  calls: exact, promotion, distinct unsigned exact, and repeated exact.
  It observes 12 candidate visits and sequences, 16 candidate and rank
  comparisons, and pointer identity of repeated interned sequences versus
  distinct classifications. All assertions passed.
- The final independent public semantic dump test confirmed winning
  callee/deterministic output and the same 12/12/16/16 counters; a late
  ambiguity and source/selected-header/hardlink/symlink collisions did not
  publish or damage output.
- The final measured independent workload matched the counters above;
  a separate proved two-argument Strict call emitted an ELF object, was
  linked by the internal Native linker and returned 42. The ambiguity and
  no-viable-argument negative inputs did not publish dumps.
- The report serialization unit passed both acceptance and rejection
  controls with the new scope and counters. Both initial and final
  actual Strict suites passed 59/59 direct tests and 59/59 driver tests
  (20 actual executions, 39 rejected inputs with no object); the final
  trace confirmed exact selection, same conversion counts, and the
  established source diagnostics. Joint CX acceptance and process audit
  are recorded separately by their owner.

No external C++ frontend is used by the Native acceptance path.
