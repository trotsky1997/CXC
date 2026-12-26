# 03B S17: actual Native typed primary module provider

The current Native Linux x86-64 CPU provider is a deliberately closed
C++20+ primary interface slice. It does not load imports, reconstruct
source text, manufacture declarations, or implement the later importer,
general named-module linkage mangling, templates, exported class
layouts, module partitions, or standard library modules.

Use real written primary-interface source with explicitly defined C
linkage scalar exports and optional explicit static internal helper
definitions. Example:

```cpp
export module example.math;
static int helper(int value) noexcept { return value; }
export extern "C" int answer(int value) noexcept { return helper(value); }
```

The C language linkage is deliberate: the public object uses the actual
canonical C ABI symbol already proved by the Native compiler. The module
record identifies the provider's actual named primary interface and its
exports; it is not yet general C++ module attachment/mangling or an
importer. An exported C-linkage declaration in this closed slice is not
evidence that all named-module-linkage C++ ABI forms work.

## Real source and typed contract

The actual module-intent parser provides the borrowed declaration AST,
source locations, written export forms and fragment identities.
The provider checks that its semantic translation unit is the actual
same declaration pointers, in the same non-import order; a missing,
reordered, or ambiguous origin cannot produce an accepted record.
The actual Native Analyzer supplies each function's real global
scope binding, canonical type, entity identity, definition body and
resolved exception specification. No name-based inference of a type,
function body or exported value is used. The prior Native Strict
source proof must contain every one of these actual concrete checked
function entities exactly once. A source proof alone does not certify
initialization, code generation, ABI, or object/BMI publication: all of
the prior actual LowIR CFG, initialization, machine, ABI and object
proofs still apply.

Actual typed export records carry the identifier, canonical C symbol
name, exact scalar result and parameter representation (void result,
i32, u32, bool), resolved noexcept fact and the actual identifier
location. A borrowed FunctionEntity identity allows the driver to tie
the typed export to its emitted real ABI symbol while the graph lives.
The provider supports at most 64 parameters and bounded actual
declaration records. The exact semantic type must be concrete and
canonical; arbitrary pointers/references, classes, variadic/default
arguments, unsupported type roles or hidden member arguments are not
admitted. Noninline, nontemplate concrete bodies only; no guessed
mangling, incomplete forward declarations, default values, duplicate
function identity or duplicate function spelling in this restricted
provider. Reserved identifiers and actual runtime-provided public
symbols are not accepted as provider exports.

A nonexported definition must be actually internal and explicitly
static; unused private functions can be pruned by the actual object
compiler, and a source count is not a claim that every private
definition is emitted. Private-fragment static helpers are never
included in public typed records. Native supports the C-linkage
definition subset, rejects explicitly internal exports, and does not
treat an ordinary nonexported named-module-linkage function as static.
Private-fragment exports, nonchecked granularity/attributes/visibility,
other unsupported declarations (including class/alias/namespace
interfaces) and missing actual body facts fail closed. Some of these
forms are perfectly lawful standard C++ outside this narrower Native
provider profile; "unsupported" is not a claim of standard ill-
formedness. Actual imports/partitions/global fragments/includes remain
explicitly out of scope. Failure cannot leave usable partial export
records in the typed result.

## Actual artifact and tests

The driver owns the real bounded structured BMI, exact object export
closure, checked serialization/readback and transactional publication.
The dependency scanner's P1689 rule locates build dependencies but does
not stand in for a typed BMI or an importer.

The independent direct unit uses the real module parser, same AST
projection, Analyzer and Native Strict policy. The accepted example
contains four exported scalar forms and two internal static helpers,
including a private-fragment definition; actual record positions,
canonical typed identities and checked functions are verified. Controlled
in-memory shuffled origin and removed source-proof identity are rejected
without emitting partial records. Other actual typed source examples
exercise explicit C export vs static, nonexported external, unsupported
private type and pointer signature, duplicate helper names, inline
definition, default parameter, redeclaration, unproved arithmetic,
and parse-time imports/private export. The uninitialized scalar example
deliberately passes the source identity gate but must fail the real CFG
initialization proof in public compilation.

The actual Native CLI compiles the real interface into its verified ELF
object and structured provider BMI; real BMI inspection must return the
same typed records/locations, while private names do not become public.
An independent ordinary C-linkage consumer links the actual object
and checks all four ABI forms, executing 42; it is explicitly not an
importer. Thirteen negative provider sources are compile-only and must
reject at the actual source line without publishing object, BMI, facts
or safety outputs. No invalid object/BMI is executed. Tests and this
draft preceded the shared S17 CXC build. Actual initial shared compiler
build succeeded (17,378.201040 ms, exit 0); first actual public
provider route then failed with the existing outer driver
`unsupported driver option: --module-provider=lane.editor`.
The driver owner corrected the real missing outer option allowlist and
performed the necessary single-TU shared relink (7,330.088372 ms,
exit 0). No typed-provider rule or test expectation was relaxed.

- Actual direct typed provider unit passed **16/16**, wall 5.701 s.
  The same real six-function declaration projection produced four
  public records, two internal source definitions and one private
  fragment definition, with eleven actual scalar result/parameter
  checks. Actual shuffled-origin and missing-source-proof models
  rejected without partial records. The source-level uninitialized
  case retained only source identity, not a CFG proof.
- Actual public provider CLI passed **17/17** after the real route
  fix, wall 0.111 s. Real accepted provider facts: module lane.editor,
  six typed declarations, four exports, two private source functions,
  744 serialized BMI bytes, four written/read typed records, 3,784
  actual ELF object bytes. Actual Strict summary: six checked source/
  ABI functions, five emitted machine functions, one actual pruned
  private function, five verified symbol identities, zero errors
  and unsafe findings. Both actual provider write and independent
  BMI inspect returned identical records: module_answer i32(i32)
  at 3:23; module_flag bool(bool) at 5:17; module_count u32(u32)
  at 7:28; module_sink void() at 8:24, all real C linkage/noexcept.
  The ordinary actual object consumer linked internally and ran 42.
- The thirteen negative actual CLI runs each rejected rc1 at the
  intended physical source line, no object/BMI/facts/safety output.
  Precise lines/columns: non-C export 2:12, internal export 2:19,
  nonstatic private definition 2:5, unsupported private type 2:1,
  pointer parameter 2:23, duplicate source identity 3:17, inline
  export 2:30, default argument 2:23, redeclaration 2:8, unproved
  arithmetic 3:12, uninitialized CFG read 4:12 CXN1003, unsupported
  import 2:1, and private-fragment export 4:1. None executed.
- Requested affected Native structural AST and P1689 CLI regressions
  passed: actual fragments/nested namespace/source negatives,
  six real Native P1689 scans plus five output alias protections,
  actual attributes/provider/import scan and two malformed controls,
  wall 0.253 s combined. No GNU module compiler or importer ran.
  Inherited public Native Strict **171/171**, wall 3.681 s: 60
  actual accepted ELF/internal links/runs, 87 Strict rejects and
  24 frontend/route rejects unchanged.

References:
[C++ module units and names](https://eel.is/c++draft/module.unit),
[module interface export declarations](https://eel.is/c++draft/module.interface),
[private module fragment](https://eel.is/c++draft/module.private.frag),
[linkage and TU-local exposure](https://eel.is/c++draft/basic.link),
[P1689R5 build dependency information](https://www.open-std.org/JTC1/SC22/WG21/docs/papers/2022/p1689r5.html).
