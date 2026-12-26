# S12 Native fixed scalar ABI / symbol admission (draft)

Current policy `native-abi-scope-v1`, `fullStrict:false`. The prior
actual typed source, closed same-translation-unit direct call, lifetime,
object-field, CFG/LowIR, executable machine bytes and ELF publication
gates remain mandatory. No unknown external/cross-unit function
effect proof, no generic S20, no linker/runtime or full ABI
interoperability certification. Ordinary Native ABI fixtures outside
this narrow Strict closure are separate.

## Actual semantic boundary and physical plan

The admitted SysV Linux x86-64 boundary uses only actual canonical
fixed int32/uint32/bool scalar payload (or void result), directly passed.
No pointer/reference, aggregate parameter or hidden object, variadic,
special return or unknown symbol convention. Preserve actual typed
callee identity and conversion checks; driver matches actual emitted
function/source identities, canonical source signature, actual LowIR
types and real symbol name/linkage. C and Itanium C++ source linkage
mapping are distinct observed records, never reconstructed by a guessed
name convention. Explicit weak interposition, assembler-label alias,
object alias, naked/noreturn source contract fail closed; normal
concrete template weak COMDAT is not an explicit interposition attribute.
Recognized nondefault explicit ABI convention attributes (GNU/scoped
GNU/Clang) are rejected at the actual parser attribute token rather than
being silently discarded. Explicit SysV names the actual default of
the supported Linux x86-64 route.

The independent product ABI verifier reads the **actual final selected
MIR function**, its actual declared LowIR symbol/signature, actual
entry parameter/part/return records and actual selected-call boundary
observations. No second classifier invocation. For the fixed INTEGER
profile, the first six actual argument payloads have the six
prescribed GPR locations in order; remaining actual payloads have an
eightbyte outgoing slot and incoming virtual-frame offset +16 onward.
The actual part's scalar type must agree with the canonical signature.
Return is void/no part or one matching typed RAX result location. The
actual MIR Ret can carry another physical GPR from which the real
emitter moves the result; verify its true typed width and register
shape, not assume it is already RAX. For each final direct Call/TailJump
check its target symbol has a concrete actual definition in this unit,
actual selected call boundary matches signature and outgoing GPR mask,
narrow-register subset and actual stack-byte count. Tail transfer may
not introduce a stack argument area or a different return boundary.
Final MIR stack adjustment and actual stores in each outgoing fixed
argument region are checked: aligned reservation, one complete
payload/eightbyte-slot store per required stack position, no extra
padding writes/overlap, and exact restoration in the active block.
Dynamic stack, indirect call, variadic or unknown transfer fails closed.
Actual fixed frame word-size and callee-save mask/area must fit this
profile (RBP allowed as a value register only when frame is omitted).
This verifies actual ABI plan shape and stack argument sites, not
arbitrary instruction equivalence, actual register-value dataflow
or save/restore behavior in every possible machine path.

One cached checked boundary per actual symbol, one bounded walk of
actual final MIR instruction ranges and selected plan observations;
no repeated classify_call. A selected plan may be reused by the
same final target shape after layout duplication, not reclassified.
Parameter/stack/register counts count incoming positions plus actual
final outgoing positions. Return checks count actual entry return
part, actual final return/tail boundary and call-result plan. Actual
ABI function/call, parameter, register/stack argument, byte count,
symbol/C-linkage/mangled-name and validatedABI report fields are separate
from the prior actual machine/serialized object counters. Resource
limits: 1024 parameters, bounded per-function ABI proof work/MIR
instruction/plan traversal. No output/accepted report for invalid
source or unproved ABI.

Authoritative reference: [AMD64 psABI, section 3.2.3](https://gitlab.com/x86-psABIs/x86-64-ABI/-/blob/master/x86-64-ABI/low-level-sys-info.tex),
[Itanium C++ ABI, external name mangling](https://itanium-cxx-abi.github.io/cxx-abi/abi.html).
Direct in-memory production unit `dev/tests/native_strict_abi_unit.cpp`
checks actual call/entry/return shapes and controlled invalid
width, location, symbol, stack reservation/store/restore, tail,
dynamic/interposing convention boundaries. No malformed object or
instruction sequence is emitted or executed. The source direct typed
fixture unit and independent actual public CLI
`dev/tests/native_strict_scope_cli.py` check actual eight parameters
including two stack payloads (signed int and bool), actual
bool/unsigned/int return and C/C++ linkage, explicit SysV positive,
unknown extern/variadic/pointer, weak/asm-label/noreturn source,
unsupported GNU/Clang convention diagnostics, and inherited genuine
machine/ELF output proof. No invalid input executes or publishes an
accepted object. Actual counts and elapsed pending unique shared build.
