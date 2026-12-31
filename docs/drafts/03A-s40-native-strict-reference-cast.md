# S40 G1 Strict declarations of reference cast templates

A macOS C0 maintenance build targeting Linux x86-64 rejected a C++29
translation unit containing the complete SDK `cx/utility_core.hpp` and a
constant-returning `main`. Seven CXN0001 reports covered lines 9, 14, 19,
29, 41, 61 and 68. The incrementally rebuilt candidate accounts for the
first three declarations. The two constrained swaps, the dependent
default-initializer predicate and the pair template still cause four
refusals. The complete header test therefore produces no object.

## Declaration boundary

The new rule runs only for ordinary C++ units. It requires a namespace
function template with one unconstrained type parameter, a matched
definition and overload binding, one named reference parameter and a
plain `noexcept` constexpr signature. The only type transform is an
already checked dependent-member alias whose primary has both reference
removal partials. The checker verifies that family again after collection
so a later partial cannot change its meaning.

The input is either `T&&` and the result the transformed type with
`&&`, or the input is the transformed type with `&` or `&&` and the
result is `T&&`. In the last case the sole preceding statement must be
the dependent assertion negating the checked lvalue predicate for that
same type parameter. The return is a static cast to the identical written
result type from the sole parameter. The dependent cast has no typed
execution facts before instantiation. Its operand must be a direct
identifier in the empty body scope, bound in the immediate function scope
to that parameter. The check records lookup identity only.

The rule never registers an executable primary, definition or ABI
argument. It refuses defaults, attributes retained in the declaration,
explicit instantiations, demands and any specialization of those
primaries, including those selected in unevaluated operands. A private
read-only audit inspects the actual analyzer cache once when at least one
such primary exists. The full slot count is charged against the existing
Strict unit budget. Missing evidence or an excessive scan fails closed.
No public runtime API, SDK text or template substitution is added.

## Reproduction

The command below checks the four-refusal result of the historical
SDK2 compiler. Use `--before-default` instead for the two refusals
in the [SDK3 exchange check](03A-s40-native-strict-exchange.md).
Use `--before-pair` for the single refusal in the
[default probe check](03A-s40-native-strict-default-probe.md).
With all three options omitted the [template record check](03A-s40-native-strict-template-record.md)
requires the complete utility header to compile.
Run from the CXC
root using a fresh directory. Omit `--runner` if Linux x86-64 executables
can run directly.

```sh
python3 -B dev/tests/native_s40_strict_reference_cast_cli.py \
  --before-swap \
  --compiler /path/to/cxc --directory /path/to/new/results \
  --runner /path/to/linux-x64-runner
```

By default this uses the checkout's runtime headers. To check an
installed SDK, pass `--installed --compiler /path/to/sdk/bin/cxc`.
The installed mode selects the adjacent sysroot and freestanding
runtime, with no checkout include directories. If the compiler itself
requires a separate runner, pass `--compiler-runner /path/to/runner`.
The test verifies the provenance of accepted inputs and the linker
sysroot, and requires 13 installed header inputs on the complete
utility header test.

The regression checks the full SDK header diagnostics separately from
positive test definitions with different names. The latter include
the real SDK type traits. The accepted control and the three added
declarations each produced a single function at source, machine and ABI
levels. Lookup identity checks increased from two to five. The sole
named ELF symbol was `main`, whose bytes and relocations matched the
control. The internal linker validated the inputs and image, and the
Linux target returned 42. A separate positive unit still instantiated
an unrelated ordinary scalar function template.

The installed Linux x86-64 comparison used read-only SDK directories
without header overrides. Both compilers reported 13 installed inputs
for the complete utility header. The first produced seven refusals and
the second produced the four listed above. With the second compiler,
each of the four positive units used 11 installed headers. The control
and renamed-template objects were both 2,032 bytes for these test paths.
The linked 4,096-byte image returned 42. Grouped compilation still
rejected the template at its declaration.

All 33 negative inputs were refused without objects. They include
altered casts, assertions, attributes, defaults, constraints, late
transform extensions, grouped compilation, calls, address use and
explicit or implicit specializations. A control also declared an
independent reference-removal trait with an identically named alias in
a nested namespace. Qualifying the cast with that namespace was the
sole reason for rejection. A global qualifier and a changed template
argument were also refused. The `decltype` cases, both forwarding
overloads, a default argument and an unscoped enum operand each had
only the specialization refusal. These observations cover declaration
handling in the maintenance compiler. They do not prove execution of
reference cast specializations, a full SDK bootstrap or G1 completion.
