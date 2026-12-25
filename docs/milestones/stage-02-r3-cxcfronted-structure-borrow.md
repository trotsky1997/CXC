# S02-r3 CXCfronted structural AST and bounded borrowing (draft)

This stage starts at the actual released S01-r2 compiler source, not the
historical S02 branch or pending CX library. It keeps the real S01-r2
native integer/control/initialization proof, proven constant addition,
native ELF production, dependency sidefiles, and original preprocessor
contract. No future Core/SDK/semantic module BMI, aggregate/union/PMR,
general templates or Hosted checker is imported.

## Structural C++ syntax and publication

The PA5 structural parser admits the original course declarator,
namespace/declaration, statement and expression grammar and previously
implemented C++-edition-specific structures (alias initialization,
selection/consteval, multi-index/empty-subscript AST, explicit-object
declaration forms). This is an AST contract, not a claim that every
described source can undergo typed compilation or Strict execution.
The named-module syntax view only describes real module/interface/
partition, global/private fragment and import intent; it is not a
semantic BMI producer or importer. It rejects malformed or late module
syntax, caps names, attributes and top-level intent, and never
substitutes text or a hosted frontend for semantic artifacts.

The public CXC emit ast route reuses the same generic
NativeOutputTransaction as S01-r2 Strict reports and dependency files.
A private sibling stages complete regular-file output. Source and
selected header identity aliases (including hard links), symlinks,
pipes, devices and directories cannot become destinations. One actual
syntax owner is retained and released after printing each TU. A late
syntax error or write failure leaves the previous destination unchanged
and removes staging. The parser's right-recursive expression entry
uses an existing explicit stack guard; failure is a source-located
error, never an incomplete published tree. Original PA5 oracle inputs
remain unchanged.

Prepared exact independent sources: declarator grammar unit/CLI,
module intent and fragment units/CLI including budget, statement/
expression structure unit/CLI, existing C++ syntax CLI, transaction
unit and actual publication/resources CLI (many TUs under fixed
address-space limit and actual EFBIG), expression stack unit/actual
producer, and separate source span/precedence/stack/goto safety
boundary trace. These are structural tests. Actual Strict program
execution does not implicitly follow from AST success.

## Bounded native borrowing

The public scoped mode uses the sole current name native-borrow-scope-v1
in actual CXCfronted capability/plan and report, not the earlier
scalar-only scope. Full Strict remains false. The previous scalar
programs and actual initialization checks remain required. With
resolved actual automatic object/reference identity and original
physical source, an immutable direct local scalar reference to a
live immutable owner is admitted only after both typed scope and
independent pre-optimizer LowIR initialization proof. Actual local
or temporary reference escape yields CX2004; arbitrary origins,
mutation/rebinding, unknown effects or unproved accesses reject as
CXN0001. The LowIR closed alias proof examines every actual pointer
definition and use: fixed direct scalar-slot address, one binding
store, pointer-slot load, and full-width readonly access to the
same owner. The CFG solver checks binding and referent initialization
independently. Indirect mutation, pointer escape, unknown arithmetic,
other aliases and aggregate storage remain unsupported. IR is not
rewritten to force acceptance. Failed proofs publish no object/depfile.

The summary closedAliasReads counter is actual projected reads;
referenceBindings counts source bindings. The independent positive
CLI must make Native ELF and link/run with CXC's internal linker.
The validated LowIR unit covers both kinds of uninitialized reads,
indirect write/rebinding failures, and independent positive. Typed
fixture and independent borrow CLI also exercise positive direct
alias/branch results, actual mutant/escaping negative, and retain
S01 scalar/numeric controls. No negative is executed and no whole-
program/full C++ borrow guarantee is asserted.

Actual exact S02-r3 compiler results:

- The unique fresh production link completed. On the separate released
  S01-r2 based source tree the unmodified PA5 make runner generated 341
  actual status records for 341 original inputs and references; the
  original comparator exited zero (341/341).
- Nine independent actual Native CLI groups exited zero: declarator
  grammar (two TUs, nine negative cases), statement/expression grammar
  and exact source diagnostics, named-module fragment syntax and
  ordinary module unsupported gate, existing explicit-object/multi-index
  syntax (5 positive/6 negative), module syntax budget (4096 imports,
  seven exact structural/resource refusals), expression stack guard,
  AST publication/resources, closed readonly scalar alias, and retained
  Native Strict driver/dependency/identity gate.
- All eight independently built production-object unit programs exited
  zero: declarator grammar, module declaration intent, module fragment
  AST, statement/expression, expression stack guard, validated LowIR
  readonly alias, actual output transaction and actual report.
- Real publication fixture generated 48 TUs, 96,000 class AST nodes and
  39,597,804 output bytes with 256 MiB address-space limit; true
  source/header/hard-link/symlink/late invalid input/EFBIG transaction
  refusals preserved prior or did not create new output.
- Fresh typed scope unit 31/31 and public Native CLI 31/31. Nine actual
  Native ELF/internal-link executions; 22 rejected sources published no
  object. Four readonly scopes (simple, nested, shadowed, branch) report
  actual closedAliasReads 1/1/3/2. Five true lifetime escapes at 4:12,
  5:12, 3:12, 3:12 and 6:16 emit CX2004. The actual indeterminate
  self-initialized owner has a closed alias read and CXN1003 at 3:21.
  Unknown reference chains/mutable owner/mutable view/temporary
  extension fail closed CXN0001. The S01 literal arithmetic 42 result
  is retained; no unsafe source was executed.
- Independently exercised alias CLI has two genuine Native ELF/internal
  linker/run42 positives, counts 1 and 2, plus actual mutable rejection
  and CX2004 escape, no output. The real existing CX consumer unit
  accepts the actual readonly report and diagnoses the actual escaping
  report, without substituting a hosted report.

The separately instrumented actual AST trace passed on this exact
Native binary. It produced 2048 ordered expression AST subtrees, raw
tokens 16402 / peak_window 4096 / checkpoints 2054 / rewinds 2049 /
peak_nesting 4 / syntax arena 2 MiB. Actual 64 parenthesis depth
accepted; actual 16384 depth rejected under fixed 2 MiB child stack,
twice preserving or withholding output at 1:1136. Physical included
header diagnostic was broken.hpp:3:28; presumed source #line diagnostic
was virtual-structure.cpp:73:28. A valid goto/label AST is structurally
admitted while the same actual user Strict compilation rejected
CXN0001 at 2:3 without ELF. Cloud ptrace is not observed; real
Thinkbook exec audit remains the independent joint-stage gate.
The actual pure-CX consumer execution/audit uses the same final
Native binary and is not claimed by this standalone compiler patch.

## Exact first physical source byte (joint integration correction)

The actual pure CX default Native Strict integration exposed a declaration
diagnostic at file main.cpp but 0:0 for an unsupported class at the first
source byte, while subsequent source points were accurate. SourceFiles
assigns each inclusion a real uint32 physical range beginning with the
main file at offset zero; its absence sentinel is kNoLocation (UINT32_MAX).
The actual AST location for the first class-key token is therefore 0,
not absent. The report boundary now distinguishes the real absence
sentinel from a genuine zero-byte position and uses the same SourcePositions
physical/presumed coordinate resolution as every other source diagnostic.
This is not a guessed location, a weakened fixture or a change in the
class/aggregate admission contract. Unsupported class compilation still
fails before object publication.

The dedicated direct typed unit and public Strict fixture now include
a source starting with an aggregate class-key at byte zero; actual
CXN0001 must refer to line1,column1, with no published object. Any
genuinely unlocated whole-unit finding retains 0:0 by explicit sentinel.
The original joint failure is preserved. Actual corrected exact compiler
result: the only production increment (scope and driver TUs) linked.
The direct actual first-byte class compile exits 1, reports CXN0001 at
1:1, and does not publish object. The updated direct typed unit and
actual public CLI each pass all 34 cases (previous 31 plus three).
The raw typed first-byte source location is actually zero and resolves
to 1:1; a genuine no-definition unlocated proof remains raw UINT32_MAX
and reports 0:0. First-byte safe scalar produces ELF and executes 0.
Ten actual legal programs run and 24 rejected compilations publish
no object. Parser/AST production and earlier original PA5/resource
tests are unchanged; no redundant full PA5 rebuild. The final pure CX
position and necessary positive rerun is the remaining joint evidence.
