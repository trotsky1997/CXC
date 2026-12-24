# Module syntax at the native interpretation boundary

The current native syntax/semantic pipeline has no named-module declaration
attachment, export-visibility environment, imported semantic graph or BMI reader.
The existing hosted CX module graph and the SDK's `cx/std.cppm` are real compiled
module materials, but that hosted path cannot produce interpreter LowIR.
Therefore native interpretation does not claim named module or `import std`
support. It never removes `module`, `import` or `export` text to make a TU parse.

The ordinary native parser now recognizes unsupported module constructs at a
C++20+ namespace declaration boundary using its real preprocessed tokens.
It distinguishes module interface/implementation/partition declarations, global
and private fragments, named/partition/header-unit imports, `std`/`std.compat`
imports, and export declarations/blocks. It does not scan comments or inactive
preprocessor branches as source declarations. A declared type with an ordinary
contextual spelling remains a type, and function/local identifiers keep their
normal grammar.

On a source lowering failure, the CXC interpretation driver consumes an owned
per-invocation syntax issue. Its existing `cxc.interpret.v1` error record contains:

- `code: "unsupported"`, `phase: "module"`, and a specific `feature` kind;
- the actual translation-unit path and module/import spelling;
- `module.identity: null`, since a semantic module identity was not established;
- the frontend's presumed source file, line and byte column, including `#line`;
- the original compiler diagnostic in `rawDiagnostics`.

The first unsupported construct stops lowering; earlier temporary LowIR outputs
are still released by the multi-source owner. The native parser remains the
authority, including macro expansion and included-source locations.

`.cppm`, `.ixx`, `.mpp` and `.cxxm` input paths now reach this real C++ frontend
instead of failing extension inference. CX native project `modules` and
`moduleInterfaces` intent likewise reaches the parser after ordinary source/path
and interface-scope checks. No hosted module mapper, discovery or implicit BMI
build is started. BMI/mapper flags are rejected rather than silently ignored.
An argument-only `--plan` does not read source and does not establish that module
syntax is interpretable; its capability fields explicitly report modules/import
std unavailable.

The supported application route remains ordinary C/C++ translation units with
real header declarations and existing symbol lowering. The workspace member
`cxc-interpreter-packet` is an actual SDK-header/multi-TU consumer using bounded
input and owning memory streams. It is not presented as an ISO module substitute.

The parser/capture unit source and CXC/CX project integration test sources cover
the boundary and application route. None were compiled or executed in this work.
