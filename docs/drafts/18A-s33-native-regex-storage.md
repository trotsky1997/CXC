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
