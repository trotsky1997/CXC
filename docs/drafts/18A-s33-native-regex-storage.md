# S33 actual Core Regex state storage, unchanged Native compiler

The public Core RegexStateStorage alias (int[64]) used for the bounded
program opcode, byte and two target arrays is tested directly against
the actual released S32 Native CXC. Existing S31 fixed scalar array
proof and S32 extended byte scope are sufficient for direct bounded
automatic representation witnesses. No compiler product change, new
safety scope, general dynamic indexing or full Regex implementation
Strict claim. Matcher/parser ordinary native tests establish the actual
bounded work and checked algorithm semantics separately.

The positive source includes the actual public Core header. Four direct
local typed arrays explicitly initialize all 64 elements each, then
write/read representative endpoints; the physical certificate must
have 256 exact scalar regions, 260 stores, eight loads, 12 source
bound checks, validated LowIR/machine/object/ABI, and a real internal
Native executable returning 42. The test is a direct representation
witness, not an implementation of the matcher. Negative sources using
the same actual public alias exercise literal upper/lower bounds
(CX3001 definite), runtime index (CX3003 unsupported), partial explicit
initialization (CXN0001 unsupported) and local reference escape
(CX2004 definite). None may publish an object.

Actual observations follow using unchanged released SDK.

## Actual first-candidate observations

The unchanged released S32 installed SDK on dedicated wslc passed
all eight exact S33 invocations on its first attempt (outer
0.938374209 s). No CXC production compilation or rebuild. The
positive public-alias source completed one function with 1 alias
check, 4 array layout checks, 4 lifetimes, 12 bound checks,
8 checked reads, 4 checked writes and 256 exact physical regions
(the reported byte subset was zero). Actual physical field loads
8 and stores 260 (256 full initializations + 4 mutations).
Source expressions 309, type identity checks 2631, conversions 301;
4 initialization partitions; CFG nodes 2328, edges 2324, work
3618 and edge work 3614, 581 instructions in 22 blocks; actual
machine 294 instructions/2636 code bytes, 14 branch checks, 11
relocation checks. All LowIR, machine, object and ABI validation
accepted with zero errors and unsafe operations. Native object
4728 bytes, compile 141272953 ns.

The real internal cxclinker accepted two objects with installed
runtime archive checked (two archive members decoded, none
selected), 10 input relocations, text 2807 bytes and final
executable 4096 bytes in 119423916 ns. Actual target returned
42 in 7400219 ns.

Five negative uses of the actual public alias returned rc1 and
published no object: upper index at 4:10 and lower index at
4:3 CX3001 (definite); dynamic index at 4:10 CX3003
(unsupported); partial explicit initialization at 3:3 CXN0001
(unsupported); local reference escape at 4:10 CX2004 (definite).
Measured negative times were respectively 76067042, 88051431,
78212083, 89577387 and 69021138 ns. These figures describe
observed work of the bounded witness, not a comparison or
general proof of the dynamic regex engine.
