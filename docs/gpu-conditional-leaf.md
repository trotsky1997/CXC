# Native conditional return leaf

The optional native leaf stage consumes a small real control-flow shape:
one direct I32/U32 argument, an entry Branch testing that argument, and two
distinct successor blocks returning I32/U32 constants. Each successor may
have a direct literal Return or a Const immediately followed by Return.
The three blocks may list the true and false successors in either layout
order. The result and argument are ordinary direct scalar ABI values.

The LowIR recognizer follows the branch's actual block operands. It does
not infer a condition from the order of the successor blocks. Both
successors must be present, terminate at their own return, and contain
only the accepted constant-return shape. Other work, slots, named code
labels, nonconstant returns, indirect/object boundaries, unknown branch
forms and other target ABIs retain the normal selector path.

## Encoder and normal consumers

The x86-64 encoder uses TEST on the incoming 32-bit register and a short
conditional branch over the true constant-return sequence. The AArch64
encoder uses CBZ W0, then MOVZ, optional MOVK and RET for each value.
Its CBZ displacement is relative to the branch instruction itself and
includes that instruction's four bytes before the true return sequence.
The existing CUDA kernel invokes this same host/device byte encoder.

The normal typed LowIR descriptor selects ConditionalI32 and records
the entry branch and both successors' actual instruction ids. CPU and
CUDA dispatch in the native adapter consume this descriptor and return
bytes owned by the same function symbol. This is connected to the
ordinary native object compilers, rather than a standalone byte display.

The encoder returns offsets for the true and false value materialization
and return instructions. Source rows for a direct literal Return begin
at its value materialization. An explicit Const and Return each retain
their separate positions. The adapter reports three, four or five actual
LowIR instructions and two returns. The x86 object emission counter uses
that return count, with the existing symbol/COMDAT/visibility/unwind/line
handling preserved.

The default CPU execution device keeps the existing selector. An automatic
request may use CPU when the optional CUDA stage is absent or fails.
An explicit GPU request reports a device error for an eligible leaf
whose CUDA stage cannot run. The AArch64 object consumer retains its
existing automatic native-selector fallback when GPU encoding is not
used. The selected target ISA, object format and register ABI do not
change with the execution device.

## Unit source

The existing dev/tests/gpu_conditional_codegen_unit.cpp now contains
fixed CPU target bytes and source offsets, actual LowIR text input,
direct and materialized return source positions, actual x86/AArch64
ObjectFile paths, instruction/return counts, unsupported-body/ABI
fallback and explicit CUDA-unavailable behavior. The CUDA build submits
fixed x86-64 and AArch64 records plus a per-record unsupported ABI.

The source uses the existing leaf-conditional CPU/CUDA test closure.
No production translation unit was added beyond the already registered
conditional encoder. No build, compiler, test or generated target code
was executed during implementation.
