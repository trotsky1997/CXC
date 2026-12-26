# S19 Native production diagnostic facts (draft)

The explicit Native compiler request `--diagnostic-facts=PATH` creates a
structured diagnostic document alongside the existing normal compiler
result. It is opt-in, not a second language analysis and not a Hosted
frontend text decoder. Do not derive source edits from a diagnostic alone.

* Schema `cxc.native-diagnostic-facts.v1`, scope
  `native-production-diagnostics-v1`, frontend `CXCfronted`, target
  `linux-x64`, actual source, accepted/complete state, diagnostics in
  actual emission order, diagnosticCount, omittedDiagnostics and actual
  source-manager location/range requests. A genuinely clean compilation
  has zero diagnostics and no location/range work.
* Each record has severity, actual compiler stage, original message, code
  (only an existing real rule ID is retained, otherwise null), location
  and range. An actual source-manager point reports presumed file/line,
  one-based byte column and observed system status, or null when that status
  is unavailable in a later mapped point. A real first-byte location is
  offset zero; UINT32_MAX is the reserved missing-location sentinel.
  The range is either null or explicitly `source:"written-token"` with
  actual inclusive start/end from the already retained direct-token
  source map. It is not a guessed whole expression. No range is invented
  for macro-expanded/ambiguous tokens, synthetic source, mapped #line
  aliases or late-stage findings that carry only a point. Unknown points
  remain null. No formatting-text parsing, re-lexing or new token index.
* The existing preprocessing warning sites observe only actual emitted
  warnings, including #warning and language/line-splice diagnostics.
  Suppression emits nothing; warning promotion uses the real error
  exception. SyntaxUnit retains actual lexer, preprocessor, parse and
  supported module route failures before their normal messages are
  rendered. Semantic/Strict/lowering/physical compiler failures are
  attached by the corresponding actual production driver path, not an
  inferred error from an exit status. Unknown no-location driver errors
  are labeled honestly. No speculative note or inferred rule ID.
* Capture is bounded to 4096 records, 64 KiB per textual field and 2 MiB
  aggregate retained textual data. Explicit incomplete result and
  omittedDiagnostics count indicate a breached bound; no fabricated
  placeholder diagnostic and no silently accepted incomplete report.
  Deterministic UTF-8 JSON escaping preserves valid Unicode and controls,
  replaces malformed host sequences with U+FFFD, and performs no
  unsafe rendering. Treat returned file names and messages as data.
* A failed source compilation may publish the genuine failure diagnostic
  document while preserving prior object and typed facts; never report a
  failed source as a usable new object. Strict rule IDs are carried from
  actual safety findings. Ordinary CXCfronted diagnostics do not claim
  arbitrary external-body safety (S20 remains separate).

Direct units exercise actual compiler preprocessor/parser source paths
and bounded serialization; the independent CLI tests clean, warning,
same-source repeat, suppressed/promoted warnings, source/parse/semantic
failures, actual written-word range, macro and #line point-only evidence,
and real Strict uninitialized-object rejection. Source, tests and draft
precede the one shared actual CXC build.

## Actual observations (S19 CXC)

The exact shared Native production build linked successfully. Direct
diagnostic unit **10/10** passed, wall 4.983 s: actual clean/warning/error
parse paths, unknown point, mapped actual rule with unknown system=null,
deterministic JSON escape/UTF-8, record/field/total byte limits with
explicit incomplete result. The unit tests used exact shared CXC objects.

Independent actual public CLI initially **12/12** passed (0.101 s); the
test-only added lexical SourceError case then gave **13/13** (0.134 s)
on the same production compiler without a product rebuild. Four
accepted compilation requests, nine rejected requests; no rejected
object published and no rejected executable run.

* Clean and suppressed-warning compilation: real verified output, zero
  diagnostic records and zero source location/range queries.
* Actual C++23 #warning at 1:2 with the original quoted message:
  one warning, no invented code, no range; the same source requested
  twice yielded byte-identical diagnostic documents. -Werror actually
  promoted to a real preprocessing error; #error and missing include
  actually failed at 1:2. All these recorded one real location and one
  optional range query, with no fabricated range.
* Actual lexical unterminated-comment SourceError, source first byte
  (1:1), null range; actual parser error at 1:13 with physically retained
  token range 1:13–18. Undeclared name semantic error 1:21, exact actual
  written identifier inclusive byte span 1:21–31 and null code.
  Macro-produced name at 2:21 and #line remapped
  reported-name.cpp:71:21 are actual points with null ranges.
* Actual Strict uninitialized scalar read reports CXN1003 at 1:28,
  original production message, unknown later mapped system classification
  null, no available range, zero additional source-manager queries.
* Affected previous actual S17 provider **17/17**, S18 importer **18/18**,
  module AST, Native P1689 six actual requests/five alias protections,
  module attributes and malformed rejections, inherited Native Strict
  **171/171** all passed (combined 4.179 s). No Hosted frontend, full
  safety claim, unrelated validation, or baseline was introduced.

References: existing [diagnostic facts contract](../diagnostic-facts.md);
[C++ preprocessing directives](https://eel.is/c++draft/cpp);
[diagnostic/source line controls](https://eel.is/c++draft/cpp.line);
[JSON interchange RFC 8259](https://www.rfc-editor.org/rfc/rfc8259).
