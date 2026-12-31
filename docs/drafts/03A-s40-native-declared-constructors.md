# S40 G1 aggregate classification for declared constructors

The fourth installed Linux SDK misclassified a class with a deleted
default constructor as an aggregate in C++20, C++23 and C++29. For
example, the ordinary C++29 compiler rejected the assertion below.
Aggregate initialization had incorrectly allowed the empty list to
bypass the deleted constructor.

```cpp
template<class U> void receive(const U&);
template<class V> inline constexpr bool observed = requires { receive<V>({}); };
struct Missing { Missing() = delete; };
static_assert(!observed<Missing>);
```

`Analyzer::note_user_provided` now marks classes with any user-declared
constructor as ineligible for aggregate initialization starting in C++20.
This runs before the early return for a first declaration with
`= default` or `= delete`. It leaves the separate user-provided
classification for layout and the earlier editions' aggregate rules
intact. No special case was added to the SDK, requirements checker,
overload resolution or Strict rules.

## Reproduction

Run from the CXC checkout using a new directory.

```sh
python3 -B dev/tests/native_s40_declared_constructors_cli.py \
  --compiler /path/to/sdk/bin/cxc --installed \
  --directory /path/to/new/results
```

Omit `--installed` to use checkout headers. Use `--compiler-runner` and
`--runner` when the compiler and Linux target require launchers.

The macOS maintenance build and fifth installed Linux SDK passed
aggregate classification controls in C++11, C++14, C++17, C++20,
C++23 and C++29. Each version checks a plain aggregate, explicit and
user-provided constructors, deleted and defaulted default constructors,
a deleted copy constructor, a defaulted move constructor and a class
template. Eight negative cases in C++20 and C++29 rejected direct and
copy list initialization of the deleted type, a deleted class template
constructor and member-wise initialization of a defaulted nonaggregate.

The C++17, C++29 and SDK executables returned 42 on Linux x86-64. The
SDK case includes the complete utility header and checks the actual
predicate on an integer and classes with deleted and explicit default
constructors. The existing parenthesized aggregate constructor fixture
also compiled with the maintenance build and returned 42 in C++17 and
C++23. The four Strict declaration regressions passed on both this
build and the fifth Linux installation.
