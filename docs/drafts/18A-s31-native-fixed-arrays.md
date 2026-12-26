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

## Actual first-candidate observations

The retained genuine S30 configured cache was moved to its S31 task root
(724 actual dependency paths relocated, fourteen published changed dev
paths already byte-identical). The normal compatible CXC build performed
nine actual C++ compiles plus link in 14.643304098 s, rc0. No product
correction/rebuild. Fresh actual core SDK installed 38322952 bytes, runtime
compile 18848367 ns.

The real standalone Native fixed-array CLI passed 9/9 first time.
The accepted direct array source reported alias/layout/lifetime 1 each,
bounds 3, reads 2, writes 1, 4 exact physical scalar regions. Actual
object memory regions 4, field reads 2, field writes 5 (four distinct
initializations and one mutation), CFG nodes 24 and work steps 33,
actual object 2176 bytes. Real compile 7519812 ns, Native internal link
3535717 ns, executable return42 in 247770 ns; validated actual LowIR,
ABI/machine/object/image requirements. Six negative actual cases refused
without object publication: -1 and upper bound4 both CX3001 definite at
2:45; unknown index CX3003 unsupported 2:49; partial initialization
CXN0001 unsupported 2:13; local element reference escape CX2004 definite
2:49; out-of-scope capacity65 CXN0001 unsupported 2:13.

Actual direct typed regression unit linked the already configured engine
objects in 6856775259 ns and passed 181/181 in 154429647 ns. Inherited
Native Strict CLI 171/171 actual passed in 3522468841 ns, and the prior
S30 active-union 11/11 actual passed in 75216176 ns. These use the same
final S31 compiler and no extra product build. These counts describe
actual bounded work, not a claimed general container proof or timing
speedup.
