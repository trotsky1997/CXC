# Native module and textual header identity

CXC supports importing a native named module and subsequently including the
textual header from which that module exposes global-module entities. The
declarations must describe the same entities and satisfy the normal C++ ODR,
linkage, module attachment and visibility rules. A named-module-owned class is
not interchangeable with a separate global-module class of the same spelling.

This applies to the Core package's global-module-fragment interface:

```cpp
module;
#include <cx/core.hpp>
export module cx.core;
export namespace cx {
using ::cx::Bounded;
using ::cx::Error;
using ::cx::Result;
// Other public Core names follow the same pattern.
}
```

The using-declarations expose the original entities. They do not manufacture a
second set of Core classes, change the native ABI, or require users to preinclude
standard-library headers before importing the module.

## Valid ordering and the former false conflict

The following is ordinary C++23 and remains ordinary C++ in the six-flag C++29
profile. It requires no header-unit conversion and no CXC-specific syntax.

```cpp
// types.hpp
#ifndef EXAMPLE_TYPES_HPP
#define EXAMPLE_TYPES_HPP
typedef struct State { int value; } State;
struct Holder { State value; };
#endif
```

```cpp
// interface.cppm
module;
#include "types.hpp"
export module example;
export using ::Holder;
```

```cpp
// consumer.cpp
import example;
static_assert(sizeof(Holder) > 0);
#include "types.hpp"

template<class A, class B> inline constexpr bool same_type = false;
template<class T> inline constexpr bool same_type<T, T> = true;
static_assert(same_type<decltype(Holder{}.value), State>);
int main() { return 0; }
```

The `sizeof` expression makes the imported class and its member type necessary
before the textual declaration is parsed. Previously, the hosted frontend could
load both the implicit class tag and its same-name explicit typedef, then try to
merge a new class tag against the typedef first. It reported a conflicting
declaration before reaching the matching implicit tag. The error depended on
the order in which other reachable declarations were loaded.

That same mechanism appeared with Windows UCRT's `_Mbstatet` named struct and
its same-name typedef, and with glibc's `pthread_attr_t` named union and typedef.
Including another standard header before `<string_view>` could change when
the imported declarations were loaded. The library declarations themselves do
not need replacement types or different linkage names.

## Scope of the frontend correction

`sdk/patches/15-gcc17-global-module-class-tags.patch` changes the existing hosted
frontend's `check_module_override` lookup. For a non-attached, implicit,
non-template class declaration, it first searches the existing global mergeable
slot for the corresponding implicit tag. The class-type predicate includes
structs, classes and unions. The existing `duplicate_decls` function still
performs the actual match and reuse of the imported entity.

The original scan remains the fallback. Matching of named-module-attached
declarations, template declarations, namespace declarations and explicit aliases
continues through the existing paths. An alias of `int` or of another class is
not a license to introduce a new class using the alias's spelling. Named module
attachment conflicts continue to be rejected.

This correction does not add a general ODR equivalence checker. Programs with
inconsistent definitions remain subject to the standard's diagnostic and
no-diagnostic-required rules. It does not disable Strict or change its union
member-access policy. Regression programs can verify union type identity and
cross-TU exchange without performing union member access in Strict mode.

## Source preparation and identity

The normal `sdk/prepare.py` workflow discovers sorted `sdk/patches/*.patch`
inputs, applies them with `--fuzz=0` to the pinned GNU archive, installs the GNU
extension fragments, and records their hashes in `.cxc-source.json`. The new
patch participates in that generation identity and the installed
`share/cxc/gcc-source.json` record. No private edit to an external GNU tree is
needed to reproduce the change.

```sh
python3 -I sdk/prepare.py --archive /path/to/pinned-gcc.tar.xz \
  --src /path/to/new-prepared-source
```

Use a new source directory and new BMI directories for each compiler or changed
input set. The targeted increment rebuilds `cp/name-lookup.o` and relinks the
hosted frontend against the separately recorded unchanged objects and archives.
An increment by itself is not a whole-engine, self-host or release proof.

## Regression checks

The maintainer regression uses Python's standard library and the selected CXC
SDK. It does not add a Python dependency to CX or CXC users' runtime.

```sh
python3 -I sdk/tests/module_header_merge.py \
  --cxc /path/to/private-sdk/bin/cxc \
  --work /path/to/new-test-directory \
  --json /path/to/module-header-merge.json
```

The default profiles are C++23 and six-flag C++29, each in Strict and ordinary
mode. Cases cover both header/import orders, prior loading through an exported
class, same-name and indirect typedefs, anonymous typedef classes, both union
declaration forms, constexpr standard-library interfaces, canonical type
identity, and native cross-TU exchange. Successful valid programs are linked
and run. Ill-formed alias and module-attachment controls are compiled only and
must retain the relevant diagnostic.

The same regression is registered as `driver/module-header-merge` in the normal
hosted SDK suite:

```sh
python3 -I sdk/tests/run.py --cxc /path/to/private-sdk/bin/cxc \
  --match '^driver/module-header-merge$' --json /path/to/hosted-report.json
```

## C++ rules and implementation background

- [C++23 global module fragment](https://timsong-cpp.github.io/cppwp/std23/module.global.frag)
  describes attachment to the global module and declaration reachability.
- [C++23 program and linkage](https://timsong-cpp.github.io/cppwp/std23/basic.link)
  identifies corresponding externally linked declarations and illustrates that
  exporting a using-declaration preserves the existing entity.
- [C++23 typedef declarations](https://timsong-cpp.github.io/cppwp/std23/dcl.typedef)
  defines aliases as names for existing types.
- [C++23 one-definition rule](https://timsong-cpp.github.io/cppwp/std23/basic.def.odr)
  gives the conditions for matching global-module definitions across TUs.
- [WG21 P1811R0](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1811r0.html)
  explains why a reachable global-module definition must not alone prevent
  subsequent textual inclusion in another TU.
- [GNU's P1811 implementation status](https://gcc.gnu.org/pipermail/gcc-patches/2026-October/733723.html)
  records the GCC 17 implementation. This correction addresses a remaining
  tag/typedef candidate-order case rather than treating all reverse textual
  merging as unsupported.
