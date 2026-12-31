# S40 G1 Strict declarations of a two-field template record

The fifth SDK refused a translation unit with `#include <cx/utility_core.hpp>`
and a constant-returning `main` at the pair declaration on line 68. The
new rule proves that declaration in an ordinary C++29 Strict translation
unit. It does not permit a specialization, a pair object or a call.

## Semantic boundary

The checker verifies a namespace-scope struct primary with two unconstrained
type parameters, two corresponding public aliases and two public fields.
It checks the identities of the semantic fields, overload entries and
constructors against the written definitions. The only optional members
are the two same-type comparisons described below. Bases, storage
attributes, default member initializers and partial specializations are
excluded.

The default constructor has to initialize the two fields with empty
parentheses, in declaration order. Each dependent operand of its
conditional explicit specifier must name the same checked
[empty-list probe](03A-s40-native-strict-default-probe.md) through the
correct nested namespace. The constructor constraint must name the
corresponding constructibility traits.

The other constructor takes two forwarding references and defaults its
two template arguments to the outer parameters in order. Conversion,
constructibility and reference lifetime conditions retain their exact
operand types. The two field initializers must use the same previously
checked [forwarding overloads](03A-s40-native-strict-reference-cast.md)
with the corresponding template argument and function parameter. The
checker reconciles the actual explicit-condition records, constraint
predicates, prototype and definition parameter bindings. Both function
bodies must be empty.

The optional equality and less-than operators must form a complete pair
of const constexpr members with one const lvalue reference to the same
class and a bool result. The checker matches their signatures, parameter
bindings, ordered field references, exact branch conditions and terminal
returns. The first comparison in the ordering member returns true
immediately, the reverse comparison returns false immediately and only
equivalent first fields reach the final comparison. Equality tests the
second field only when the first fields compare equal.

The checker observes the analyzer's existing facts without instantiating
members or evaluating dependent constraints. A single bounded pass over
the specialization cache now covers class templates alongside the existing
declaration-only functions and variables. Explicit class instantiation
roots and member demands are checked separately. Even a dependent
specialization in a pointer declaration prevents acceptance. No object
layout, ABI or grouped compilation rule was added.

## Verification

Run from the CXC checkout with a fresh results directory.

```sh
python3 -B dev/tests/native_s40_strict_template_record_cli.py \
  --compiler /path/to/sdk/bin/cxc --installed \
  --directory /path/to/new/results
```

Omit `--installed` to use checkout headers. The optional
`--compiler-runner` launches the compiler and linker. The optional
`--runner` launches the Linux x86-64 target.

The initial maintenance build and SDK6a passed five positive cases and
67 targeted refusals. With the two comparison members, the maintenance
build and SDK6b passed six positive cases and 85 targeted refusals each.
The complete utility header produced ten lookup checks and one
named ELF symbol, `main`. Its bytes and relocations matched the control
and the internal linker produced a Linux target returning 42. Renamed
one- and two-record controls also emitted only `main`. A separate unit
instantiated an unrelated scalar template.

The negatives alter field types, aliases, defaults, predicates, forwarding
arguments, overload sets, namespace lookup, initialization order and
bodies. Pointer, reference, sizeof, decltype, member-address and dependent
uses each produced only the class specialization refusal. Other controls
exercise explicit instantiations and specializations, live objects and
grouped compilation. The reference cast, exchange and default probe suites
retain their SDK4/5 historical refusal under `--before-pair`. By default
each now requires acceptance of the entire utility header.

## Ordinary comparisons

The SDK provides same-type member operators for the path identity keys
used in `driver/native_module_batch.cpp`. The following test checks the
short circuit with counted element operations, unsigned boundary values
and an ordering-only type whose first fields compare equivalent despite
different values. The installed mode includes the original
`support/path_identity.h` and exercises insertion, deduplication and
ordered traversal in the actual SDK set.

```sh
python3 -B dev/tests/native_s40_pair_comparison_cli.py \
  --compiler /path/to/sdk/bin/cxc --installed \
  --directory /path/to/new/comparisons
```

The ordinary and set programs both returned 42 under SDK6b without
header overrides. An earlier SDK6a integration used a separate stream
header overlay for both runs of the original module batch source. It
first failed at the comparator and then emitted a 318,024-byte object
with the revised utility header added to the overlay. That comparison
is separate from the installed-SDK result. No full module batch link,
Strict pair object support or self-hosting result follows from it.
