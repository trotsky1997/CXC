## Scalar integer binary extensions

The native CPU/CUDA leaf path now covers low-word integer multiplication and direct two-parameter variable register shifts for 32-bit and 64-bit LowIR bodies, in addition to the prior binary operations. x86-64 uses IMUL and CL-count shifts for its direct integer ABI arguments. AArch64 uses MUL and LSLV/ASRV/LSRV. The ordinary native leaf shape and source row ownership apply. The normal selector remains responsible for other body shapes and flagged operations.
