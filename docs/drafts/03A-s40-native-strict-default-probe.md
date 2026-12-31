# S40 G1 Strict declaration of the empty-list default probe

The complete C++29 `cx/utility_core.hpp` test reached one remaining
CXN0001 refusal at line 68, the pair class template. The third
installation also rejected the variable template at line 61. The
fourth installation accounts for that declaration without checking
any specialization or admitting pair construction to Strict mode.

## Scope

The checker requires adjacent namespace declarations, each with one
unconstrained type parameter and no default. The first must be a fresh
prototype for an otherwise undefined and unambiguous void function
taking one unnamed const lvalue reference to its own parameter type.
The second must be an inline constexpr bool variable template with one
dependent simple requirement. Its only operation names that function
directly with the variable template's own type parameter and one empty
braced list. The checker matches both written forms, lexical bindings,
canonical types and the analyzer's dependent expression facts. It
neither evaluates the requirement nor looks up a new specialization.

Once verified, the observer leaves the ordinary concrete function
template set. A bounded scan of the analyzer's specialization cache
covers both declarations alongside the existing cast and exchange
checks. Storage demands, explicit instantiations, runtime demands and
specializations in unevaluated operands all prevent acceptance. The
declarations add no storage, callable function, ABI or grouped rule.

## Reproduction

Run from the CXC checkout with a fresh results directory.

```sh
python3 -B dev/tests/native_s40_strict_default_probe_cli.py \
  --compiler /path/to/sdk/bin/cxc --installed \
  --directory /path/to/new/results
```

Pass `--before-pair` to verify the original one-refusal checkpoint. By
default the [template record check](03A-s40-native-strict-template-record.md)
requires the complete utility header to compile.
Omit `--installed` for the checkout's SDK headers. The optional
`--compiler-runner` launches the compiler and linker. The optional
`--runner` launches Linux x86-64 targets.

The macOS maintenance build and the fourth and fifth Linux installations
passed all four positive Strict compilations, 55 targeted refusals and
the separate complete-header refusal. Both installations consumed 13
installed SDK headers in that test. The control and the examples with
one and two renamed probes had two, four and six lookup checks
respectively. Only `main` appeared
as a named ELF symbol and its bytes and relocations matched the control.
A fourth unit still instantiated an unrelated scalar function template.

The three `decltype` cases each reported just the specialization refusal.
Other cases cover a second overload, redeclarations, defaults, a
different scope, extra requirements, changed arguments, object use,
explicit instantiation, full and partial specializations, and grouped
compilation. The Strict image with two independent probes and the ordinary
SDK image both returned 42. The latter checks an integer, an explicit
default constructor and a zero-initialized integer pair. A separate
[constructor regression](03A-s40-native-declared-constructors.md)
covers the deleted constructor classification error found during this
work. That ordinary-mode result supplies no Strict execution proof.
