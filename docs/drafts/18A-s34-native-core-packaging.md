# S34 Native Core public headers and actual cx.core module

The installed Native SDK has independent explicit components: core
(minimal native base), modules (existing cx.sdk), core-headers, and
core-module (the latter selects core plus core-headers). No combined
profile is silently invented. Only the actual fixed 25-file public
Core closure from explicit local CX support input is copied. It
includes header-only umbrella and Strict-storage umbrella, as well as
the separate declaration of the C ABI scalar predicates. The distinct
optional include root is not searched in a default compilation.
Explicit --sdk-component=core-headers requires the actual installed
Linux sysroot and pins all selected bounded regular headers before
the preprocessor; no -I original source tree is necessary. Discovery
does not read unselected optional payloads and reports actual file
count, stat extent, payload bytes when read, and component paths.
Actual compile inputs use existing pinned header and dependency facts.

The genuine installed cx.core module defines two fixed Core boundary
predicates (byte 0..255 and capacity 0..64), matching the separate
public header's C-linkage declarations. The existing Native Strict
provider produces the actual C++23 BMI and distinct ELF object.
The existing BMI decoder requires exactly bool(u32) and bool(i32)
noexcept exports and matching real callable ELF definitions; physical
validation does not authenticate unknown arbitrary machine semantics.
Consumer compiles actual C++ import declarations with the existing
ordinary native importer, and links the actually installed native
object. No push to full generic type export or arbitrary imported-body
Strict proof. Public headers and actual controlled Strict multi-TU
source group have separate consumers and bounded proof.

Installation and validation use the actual Native producer and pinned
bounded directory/file handles where applicable; no downloaded or
hosted SDK fallback. Existing base/cx.sdk selection remains actual,
no optional probe for base-only. The dedicated actual tests include
selected versus absent material, failed installer without publish,
public installed header proof, and actual ordinary module link/run.
Actual first-candidate observations follow.
