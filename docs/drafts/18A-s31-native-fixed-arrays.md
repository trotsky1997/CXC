# S31 Native Strict fixed scalar array storage

The C++23 [dcl.array](https://timsong-cpp.github.io/cppwp/std23/dcl.array),
[expr.sub](https://timsong-cpp.github.io/cppwp/std23/expr.sub) and
[dcl.init.aggr](https://timsong-cpp.github.io/cppwp/std23/dcl.init.aggr)
rules provide the source type, extent, selected element and lifetime
boundaries. This stage admits the actual public Core fixed scalar
storage aliases (not a claim of generic containers or their ordinary
dynamic operations being fully Strict).

Supported slice: automatic one-dimensional int/unsigned int array
with real canonical nondependent bound 1..64, exact full explicit
scalar brace initialization and actual layout extent/alignment;
direct noncommuted built-in indexed read/write of a checked local
through its actual array-to-pointer conversion and literal typed
index in range. Named aliases have actual semantic identity; an
alias itself cannot authorize storage or escaping pointer. Definite
literal out-of-range CX3001, unknown/dynamic bound CX3003, unsupported
lifetime/partial/large storage CXN0001 and exact local reference return
CX2004. No nested member arrays, heap/alias/loop proof or unsupported
dynamic index admission. The ordinary concrete public wrappers have
their own actual bounded capacity, active size and resource behavior
tests without inferring Strict.

The strict physical audit receives actual lowered array slot identities
and one precise nonoverlapping element region per scalar cell, with
actual placement alignment and full extent. The ordinary constant-image
initializer optimization is unchanged. Only the bounded strict-audited
array lowering emits actual explicit element stores, so the existing
LowIR initialization proof independently observes every element and
checks closed typed array projections and physical bounds (not a
source-only initialized assertion). Each projected pointer is confined
to exact scalar load/store width; escaping addresses are rejected.
Existing aggregate/union field regions and previous proof gates remain
separate. Actual capability/report coreArrayScope native-core-fixed-array-v1,
actual alias/layout/lifetime/bounds/read/write/physical-region counters.
Tests require actual accepted typed and physical proof, internal Native
ELF link and runtime result 42; negatives never publish objects.
Real build/measurements follow.
