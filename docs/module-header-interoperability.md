# Native module and textual header identity

This increment accepts the tested native named-module/header orderings,
including importing a module and subsequently including the textual header
from which that module exposes global-module entities. The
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


## Accepted 2026-12-22 source increment

The frozen implementation input is `5dcb371a151d7f7b2d98e49452e68043c1e5f4e1`.
The normal preparation record includes patch SHA-256
`6985725b4b0dd902ae72858ded7a388e97024ebe23b34904e06c8655776b75b4`
and has generation-record SHA-256
`38befc30ed76dd504e7d32522056fa9ccbe7638860ac54af156a71922c3146e0`.

| Final v2 validation | Linux x86-64 | Native Windows x64 |
| --- | --- | --- |
| Focused C++23 / six-flag C++29 ordinary and Strict calls | 388 / 388 | 388 / 388 |
| Compile-only Strict corpus | 960 / 960 | 960 / 960 |
| Selected hosted groups | 8 / 8 | 8 / 8 |
| Original Core include/import order, link and normal execution calls | 12 / 12 | 12 / 12 |
| Complete SDK inventory entries checked after validation | 2,182 | 4,145 |

The hosted module group calls the same 388-call focused test; it is repeated
integration evidence, not another 388 distinct cases. Only valid positive
programs run. Compiler-rejected programs are compile-only.

Final hosted frontends are
`20dec47cce8834a5b11679fef50bb94eb2f14fbc6270609a04c73111b2c48f5a`
(Linux) and
`38cde61bc1e2c0d95d54232f884777a253230a7afce7d2b783d2830a8d4ed3b8`
(Windows). Their SDK-manifest SHA-256 values are
`882c5c0532631b762000630278fb529b1bb8e34e1f88bf90c5d44d71c44e8af9`
and `a12955722b089d636624773b6cac411d465833a2d7e6268e7f689ce9d165c67e`.
The increment changes only the hosted frontend, `gcc-source.json` and `sdk.json`
relative to each separately preserved expected-alternative-fixed SDK.

Independent Linux review adds 83 targeted calls, including representative
type/layout identity and cross-TU value exchange, while retaining enum,
namespace, template, alias and named-module-attachment conflicts. Fresh source
preparation and independent byte/patch checks cover all 138 touched source/fragment inputs plus
the generation marker (139 items total). The final correction is explicitly limited by
`!attached`; an earlier broader candidate and its results remain historical.

Both hosts actually recompiled `cp/name-lookup.o` and relinked the frontend;
78 / 81 other unique link inputs stayed fixed. This is an accepted source and
incremental-frontend change, not a whole GNU rebuild, new joint bootstrap,
universal module/ABI guarantee or performance result. Public `.1` CX assets and
the existing standalone CXC SDK release remain unchanged. A new SDK release
requires its own packaging and downstream acceptance.
