# S32 scoped Native Strict unsigned-byte array evidence

C++23 [basic.fundamental](https://timsong-cpp.github.io/cppwp/std23/basic.fundamental),
[conv.prom](https://timsong-cpp.github.io/cppwp/std23/conv.prom),
[conv.integral](https://timsong-cpp.github.io/cppwp/std23/conv.integral)
and [expr.sub](https://timsong-cpp.github.io/cppwp/std23/expr.sub)
govern the supported representation and actual value conversions.

Extend the existing checked fixed automatic array of 1..64 cells to the
actual unsigned char fundamental type of size one. The actual S31 typed
array-to-pointer conversion, direct literal bound, complete explicit
initializer, lifetime, source-to-physical-slot identity, CFG initialization
and machine/ELF proof remain required. Admit the ordinary implicit integral
promotion of the actual unsigned byte to int, exact byte copies, and
representable typed int/unsigned-int literals in 0..255 as byte stores;
unknown or nonrepresentable narrowing is unsupported (not inherently
undefined C++). Do not admit arbitrary standalone byte locals, function
signatures, references, aggregate members, pointers, dynamic indices,
arrays with partial initialization, or loops via a broad scalar flag.

The actual emitted U8 storage is required, with one byte per exact region,
contiguous checked physical coverage and alignment 1 or AMD64 placement
alignment 16 for extents >=16 bytes. Prior I32/U32 region contract remains.
Support is confined to the actual direct checked local byte array and
implicit value conversions, not a proof of general UTF-8 or CSV processing;
the public bounded ordinary algorithms undergo separate actual tests.

Policy/version/SDK capability coreByteScope native-core-byte-array-v1.
Existing array counters count all actual checked arrays; byteReadChecks,
byteWriteChecks and bytePhysicalRegions count the actual byte subset.
Negative contract remains CX3001 definite literal OOB, CX3003 unsupported
dynamic bound, CXN0001 unsupported partial initialization/narrowing, CX2004
definite local element reference escape. Actual source/physical/ABI tests,
internal link and target runtime proof only; no external frontend fallback.

Actual measurements follow.
