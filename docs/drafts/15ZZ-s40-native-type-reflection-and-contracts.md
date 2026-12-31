# S40 ordinary Native type reflection and function contracts

These tests cover the feature catalog examples in CX and additional programs on the selected Linux x86-64 CPU SDK. This is an ordinary Native check. It does not establish Strict admission or full support for any proposal.

## Type reflection

From C++26, the preprocessor recognizes `^^` as one punctuator. The unary-expression parser builds a qualified immediate call with a real type-id as its template argument. Ordinary template substitution, lookup, cv/ref and type identity rules apply. The selected `<meta>` uses the address of a per-type variable template as a key. Empty `std::meta::info` compares differently from any type reflection and `std::meta::is_type` observes the distinction.

A bare alias has a separate identity in [P2996R13](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2996r13.html). The current name lookup rejects bare alias reflections before substitution could silently erase that distinction. An alias inside a larger type-id, such as `^^Alias*`, participates in ordinary type formation. The selected header exposes only `__CX_META_TYPE_REFLECTION__`. There is no general reflection feature-test macro. The supported expressions require the header. Entity reflection, splicing, annotations, full consteval-only type restrictions and the remaining library queries are outside this check.

The Linux SDK 6s run compiled the unmodified CX example in both C++26 and C++29, linked it with cxclinker and returned 0. Independent probes returned 42 with incomplete class declarations, named classes, enums, template substitution, cv/ref, pointer, function and array distinctions, macro token pasting, XOR and compound assignment controls. C++23 rejects the syntax. Thirteen negative inputs per newer edition cover values, malformed punctuators, missing names, aliases, placeholders, false equality, argument types and runtime queries.

## Enforced assertions

The C++26 subset checks `pre(predicate)`, `post(predicate)`, `post(name: predicate)` and `contract_assert(predicate);`. The semantic pass binds predicates to the first declaration's parameters. A later definition may rename those parameters. A result name belongs only to its postcondition. Expressions are converted to bool, with read-only access to ordinary direct variable and parameter names. The Native backend checks preconditions after argument evaluation and postconditions after the normal return value and local cleanups. Exceptions escaping the function body skip postconditions. A false predicate traps. An exception escaping a predicate reaches the termination path. The contract assertion statement also checks false predicates in constant evaluation.

For C++29 virtual calls the chosen declaration's preconditions run before those of the final overrider. On normal completion, the final overrider's postconditions run before those of the chosen declaration. The caller reuses the evaluated object and arguments. Intermediate bases do not contribute predicates. Qualified calls and indirect calls through a pointer to member use the invoked function's checks. This follows the ordering in [P3097R3](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3097r3.pdf) and the enforce model in [P2900R14](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p2900r14.pdf).

The scope is intentionally limited. The declaration path rejects repeated assertion sequences, member special functions, overloaded operators, explicit object parameters, contracted templates and constexpr functions, coroutine contracts, placeholder returns, variadic declarations and class values or references as parameters. The tests do not establish conformance for cross-unit redeclaration rules, repeated identical assertions, all predicate constness rules, violation-handler customization, labeled controls or alternate evaluation modes.

SDK 6t passed the two CX catalog examples at exit 0, plus both extended programs at exit 42 with `-O0` and `-O2`. The driver wrote identical selected-runtime objects as `main.o` and `main.obj` for each catalog example. Both depfiles named `main.o: main.cpp`. The three false predicates terminated with SIGILL. The throwing predicate terminated at status 134. A separate throwing body was caught by its caller without evaluating the postcondition.

## Reproduction

Use fresh output directories with a matching installed SDK. These tests need neither external runtime libraries nor header overlays.

```sh
python3 dev/tests/native_s40_type_reflection_cli.py \
    --compiler /path/to/sdk/bin/cxc --directory /tmp/native-type-reflection
python3 dev/tests/native_s40_function_contracts_cli.py \
    --compiler /path/to/sdk/bin/cxc --directory /tmp/native-contracts
```

An optional `--runner` must preserve absolute paths and the working directory. Container users should supply a `--violation-runner` that executes the target as a child process and propagates its signal status. A Linux container's init process handles fatal signals differently. All selected tests use the Native CPU backend and freestanding headers. No hosted headers or linked GNU compiler are required.
