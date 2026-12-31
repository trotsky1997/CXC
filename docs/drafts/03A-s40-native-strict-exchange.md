# S40 G1 Strict declarations of constrained exchange templates

The macOS C0 maintenance compiler targeting Linux x86-64 originally
reported four unsupported declarations in the full SDK
`cx/utility_core.hpp`. The revised checker accounts for the enum and
union exchanges at lines 29 and 41. The dependent variable template at
line 61 and the pair class template at line 68 still prevent that
translation unit from producing a Strict object.

## Evidence and limits

The existing inert function check now shares a bounded, read-only
specialization audit with the reference cast patterns. The recorded
function and template constraints must agree. A constrained exchange
requires the actual trailing predicate, its prototype, the corresponding
template and function parameter scopes, two mutable lvalue references
to the same type parameter, an unqualified void result and a plain
noexcept declaration. All default arguments are excluded.

Both overloads require the checked same-type predicate applied to the
parameter and its cv-removal transformation. The enum form also requires
the enum category trait. The union form matches ten ordered terms,
including the union category, exact eight-byte size and alignment and
the triviality and nothrow traits on their exact written operand types.
The checker neither evaluates a dependent constraint nor treats a match
as proof that any argument satisfies it.

The only allowed body stores the first parameter in one ordinary local,
assigns the second parameter into the first and assigns the local into the
second. The union form requires three qualified calls to the same unique
reference-removal helper previously verified in that namespace. Each
argument must name the corresponding parameter or local. The dependent
expressions have no evaluated execution facts. The check rejects retained
attributes such as used and local alignment. The parser discards some
source attributes, including deprecated and statement likelihood hints,
before this check.

The declaration supplies no permission to instantiate, emit or call
either function. The audit checks the analyzer's specialization cache,
explicit instantiation roots and actual demand lists. If more than one
candidate was specialized, the report uses the earliest definition to
avoid depending on hash table order. Grouped compilation retains its
prior refusal.

## Verification

From the CXC root, use a fresh results directory.

```sh
python3 -B dev/tests/native_s40_strict_exchange_cli.py \
  --compiler /path/to/sdk/bin/cxc --installed \
  --directory /path/to/new/results
```

Omit `--installed` to use the checkout's SDK headers. Use
`--compiler-runner` and `--runner` when the compiler and target images
need launchers. The regression first exercises the actual SDK overloads
in ordinary Native mode. It verifies both exchanged values for an enum
and an eight-byte union and returns 42. The complete header is then
checked in Strict mode. Pass `--before-default` for the two refusals in
the third installation or `--before-pair` for the one refusal in the
[default probe check](03A-s40-native-strict-default-probe.md).
Omitting both options requires the complete utility header to compile
under the [template record check](03A-s40-native-strict-template-record.md).

Independent Strict tests rename the functions and variables and use the
actual type trait headers. The control, enum, union and combined cases
emit only main, with identical machine bytes and relocations. The
combined executable returns 42. The 51 refusal cases cover altered
assignments, retained attributes, constraints and their operand types,
each missing union term, helper lookup and overloads, use in unevaluated
expressions, calls, specializations, explicit instantiation definitions
and declarations, and grouped compilation. The union use cases also
reject the concrete union layout outside the checked scalar record
scope. The specialization diagnostics are checked separately.

The macOS maintenance build and the third Linux x86-64 installation
both passed this gate and the fixed-int and reference cast regressions.
The Linux run read 13 installed headers for the complete utility header
and 11 for each independent positive declaration test. The exchange
control, enum, union and overload tests recorded two, three, four and
five lookup identity checks respectively. Both Linux exchange images
were 4,096 bytes and linked against the verified installation. These
results cover this declaration boundary only. Full Strict compilation
of CX and self-hosting CXC remain open.
