# S40 G1 Native Strict declaration checks for fixed int enums

The SDK header `cx/errno.hpp` declares `cx_errno_value` and 43 explicit
integer constants. A translation unit that only includes this header
still has to account for the definition. Changing the header to a scoped
enum or replacing its constants would change the SDK source interface.

In ordinary C++ Native Strict checking, `Check::inert_int_enum` follows
the actual namespace tag and the definition recorded by the analyzer.
It accepts a named, unscoped definition with the single written base
`int` and 1 to 256 explicitly initialized enumerators. The Linux target
must provide a signed 32-bit int and an enum size and alignment of four
bytes. Each initializer must be a typed nonnegative int literal, possibly
parenthesized, with the same value as its semantic constant. Namespace
lookup, owner, declaration identity, contiguous binding order, canonical
types and the complete run of enumerators must agree. Each definition
can be counted only once.

This check rejects retained enum attributes, including GNU packed and
ABI tags. The parser skips individual enumerator attributes and discards
some vendor attributes. The proof covers the attributes in the syntax
tree. It does not reparse source text. Implicit values, dependent values,
integer expressions, opaque declarations and mismatched bases fall
outside this rule.

Only `enumDeclarationChecks` and `enumEnumeratorChecks` record the new
enum evidence, alongside the usual type checks. The definition and its
enumerators never enter the runtime enum sets. An expression such as
`return CX_EPERM;` still needs a separate proof and must fail here.
The scoped unsigned-byte rules, grouped declarations, specialized
expected and unexpected checks and SDK symbols are unchanged.

## Verification boundary

Run `dev/tests/native_s40_strict_int_enum_cli.py` with
`--compiler /path/to/cxc --directory /path/to/new/results`. The default
uses the checkout headers. For the installed mode use
`--installed --compiler /path/to/sdk/bin/cxc`. Optional
`--compiler-runner` and `--runner` select launchers for the compiler
and generated target programs respectively. The source-language
fixture additionally reads its two project headers from `dev/src`.
Installed mode verifies all other headers against the selected sysroot.

The macOS C0 maintenance candidate targeting Linux x86-64 passed
`dev/tests/native_s40_strict_int_enum_cli.py` with C++29. The SDK header
produced one declaration and 43 enumerator checks with zero enum runtime
counters. The two-definition boundary fixture produced two and four.
The prior scoped source-language fixture retained two declarations,
eight enumerators and the checked parameter, calls and comparison.
All three programs passed object and link validation and returned 42
under the Linux runner. Ten negative cases failed without objects.

The two Linux x86-64 SDK installations also passed the three programs
and ten refusals in installed mode. The errno program used only the
installed `freestanding-errno/include/cx/errno.hpp`. The boundary
program used no headers. The source-language program read its two
project headers and exactly three installed headers. Each link proved
the same SDK sysroot used at compilation. The SDK directories were
mounted read-only, without source-tree overrides.

The seven negative inputs from `native_strict_source_language_enum_cli.py`
also produced their expected CXN0001 diagnostics in separate C++23
compilations using explicit source include directories. This is a local
compiler check. Full Strict compilation of CX and CXC remains open.
