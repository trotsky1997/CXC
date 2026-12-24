# Integer conversion leaf code generation

CXC's scalar leaf object path can encode a direct one-argument LowIR integer conversion and return through the CPU or CUDA encoder. Supported operations are sign extension from i32/u32 to i64, zero extension from i32/u32 to i64, and truncation of i64 to i32/u32. Each uses the operation's explicit LowIR source type and preserves the return instruction's source row.

The normal object path currently dispatches SysV/Darwin x86-64 and AAPCS64 targets. The value-owned encoder records also represent Win64 x86-64 argument registers. The CUDA path shares the same instruction encoding and emits a per-record status. Other conversion widths, ABI boundaries and leaf shapes retain the existing selector path.

The leaf-conversion unit target contains encoder and normal LowIR/native-dispatch test source, with a CUDA batch case when the CUDA unit target is used.
