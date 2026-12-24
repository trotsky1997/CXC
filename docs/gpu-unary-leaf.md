# Native integer unary leaf stage

The normal optional native leaf stage accepts a direct integer function with
one argument, one operation, and one return. It supports 32-bit I32/U32 and
64-bit LowIR I64 for negation, bitwise inversion, and an immediate left,
logical-right or arithmetic-right shift. LowIR I64 is sign-neutral; its
shr and ushr operations select the signed and unsigned right-shift
interpretation. Negation and bitwise inversion operate on the same 64-bit
representation for signed and unsigned source integers.

The supported native boundaries are x86-64 SysV-style integer arguments
and AArch64 AAPCS64-style integer arguments. The existing Darwin register
boundaries use their corresponding native target paths. This does not
add a Windows/COFF target to CXC. The standalone encoder's existing Win64
record also supports width 64, independently of native target support.

## Real instruction generation

UnaryIR.width is an appended field with a default of 32, retaining the
existing four-field record spelling. Width 64 emits REX.W on both the
argument move and the operation on x86-64. AArch64 uses X0 NEG/MVN and
UBFM/SBFM aliases for immediate LSL/LSR/ASR. Width 32 uses W0 and now also
supports these immediate shift aliases.

The CPU entry and CUDA kernel call the same host/device instruction
encoder. CUDA receives the width in each owned record and writes actual
target instruction bytes. It does not execute the generated target code.
Counts outside 0..31 or 0..63 are rejected, including negative values;
they are not truncated or masked into a supported count.

## Native consumption and boundaries

The describe_leaf function recognizes the actual typed LowIR Unary
Neg/BitNot or Binary Shl/Shr/UShr with a literal right operand, followed
by Return in one block. Parameter, result and produced temporary types
must agree. The parameter must be direct, without hidden result/object
boundary metadata. Variable shifts, other unary operations, extra
instructions, slots, flags or unsupported ABI combinations keep the
existing native selector path.

The descriptor is consumed by generate_leaf_object_code, including the
optional CUDA batch. The bridge preserves the owning symbol, operation
and return source locations, and the actual LowIR instruction count.
The x86 object compiler retains placement, visibility, COMDAT, unwind
and line-table handling. The normal AArch64 object compiler consumes
successful GPU bytes through its existing optional leaf path; an
automatic CPU fallback retains its ordinary AArch64 selector.

Default --compile-device=cpu still uses the normal compiler selector.
For an eligible body, auto can fall back when the CUDA stage is absent
or fails, and explicit gpu reports a device failure. An unsupported
body retains the existing per-stage fallback policy. Choosing an
execution device does not change the target ISA, object format or ABI.

## Unit source entries

- dev/tests/gpu_unary_codegen_unit.cpp retains the original 32-bit
  fixtures and includes AArch64 W0 immediate shifts.
- dev/tests/gpu_unary64_codegen_unit.cpp covers fixed x86-64/AArch64
  bytes, shift boundary counts, ABI/operation errors, actual LowIR text
  input, normal adapter dispatch, unsupported shapes and CPU fallback.
  Its CUDA variant submits a batch and checks its fixed target-byte
  fixtures and a per-record invalid-count result.
- dev/tests/gpu_native_leaf_object_unit.cpp includes actual 64-bit unary
  ObjectFile cases, x86 source rows/weak/hidden/COMDAT/unwind identity,
  and the normal AArch64 object path with truthful GPU/fallback counters.

No source, generated code, unit test, build or application was executed
for this implementation.
