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

## Actual first-candidate observations

Restored the retained genuine compatible S31 configured cache in the S32
task root: 17 published changed dev paths compared byte-identical, 724
real dependency records relocated. Normal CXC build performed four real
C++ compiles plus link in 13.050626511 s (rc0). No product correction or
rebuild. Fresh installed core Native SDK 38323088 bytes, 8 headers and
2 runtime archive members; runtime compile 16204955 ns, complete
installer actual 82331777 ns.

The exact S32 byte CLI passed all 13 actual invocations first time in
105130295 ns. Small local four-cell source: byte reads 4, writes 2,
physical regions 4; actual physical loads 4 and stores 6 (4 initializer
stores + 2 mutations), CFG nodes/work 40/49, object 2224 bytes. Compiler
6850040 ns, internal link 4338473 ns, actual target exit 42 in 284659 ns.
Large 64-cell source: byte reads 2, writes 1, physical regions 64;
actual loads 2/stores 65, CFG nodes/work 146/275, object 2400 bytes.
Compiler 15659506 ns, internal link 5001497 ns, target exit 42 in 334253 ns.
These observations are actual route work, not comparative performance claims.

Seven negative sources each returned rc1 without publishing an object:
literal -1 and upper 4 CX3001 false 2:44, dynamic CX3003 true 2:49,
partial initializer CXN0001 true 2:12, literal256 and unknown runtime
narrowing CXN0001 true 2:46 and 2:52, local byte reference escape
CX2004 false 2:61. The narrowing cases are unsupported under this policy,
not a claim of undefined modulo conversion in ordinary C++.

Direct typed unit observed 190/190 actual PASS using the same configured
engine objects (standalone test link 6996650037 ns, run 166846006 ns).
Inherited actual closed Strict CLI rc0 in 3548986503 ns, prior S31 array
CLI 9/9 in 70348310 ns and S30 union CLI 11/11 in 74842529 ns. All first
candidate; no additional compilation of product. Public Core byte/text,
UTF-8/CSV algorithm tests are independently measured CX consumers.
