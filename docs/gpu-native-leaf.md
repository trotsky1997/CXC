# Native leaf execution-device stage

The ordinary native object path now consumes an optional machine-byte stage for a narrow scalar leaf subset. `--compile-device=cpu|gpu|auto` is forwarded from the actual toolchain driver into `ObjectBuilder` for source-object compilation and into `compile_object` for serialized LowIR objects. The earlier native lexer device path remains in place.

The default CPU request keeps the existing selector/emitter. `auto` attempts the optional stage only for a matching leaf; a CUDA failure can use its CPU machine-byte encoder. Unsupported functions remain on the normal CPU selector/emitter. Explicit `gpu` returns a clear error when an eligible leaf's CUDA encoding fails. This is a per-stage execution-device choice, not a claim that the entire compiler runs on a GPU.

## Supported object path

The first native insertion supports x86_64 Linux ELF and Darwin Mach-O under their ordinary scalar SysV-style register boundary. It recognizes the LowIR helper's I32/U32 constant return or two-parameter Add/Sub/And/Or/Xor followed by Return. ABI/result metadata must permit ordinary direct scalar arguments and return.

The adapter does not replace bodies with frame slots, retained variable-debug locals, named code labels or special TLS preservation. Assembly output and requested MIR census keep the original path. AArch64 continues through its independent CPU object compiler; the shared byte encoder's AArch64 capability is not claimed as native AArch64 integration. This target table has no native Windows/COFF profile, so no COFF integration is claimed.

## Real integration

`dev/src/native/object/gpu_leaf.h` is a C++11-facing bridge. `dev/src/gpu_compile/native_leaf_adapter.cpp` is the separate C++17 implementation, containing the LowIR helper and optional CUDA references. CPU and CUDA builds need their corresponding isolated implementation object; native sources do not include CUDA headers.

`ObjectCompiler::function` consumes the returned owning symbol id, bytes and source rows. It appends the code to the existing `Image` text buffer, defines the same symbol and code range, and continues through the existing placement, visibility, alias/COMDAT, unwind and DWARF machinery. The stage does not create an executable memory buffer or another object format. Eligible frameless leaves receive the existing leaf FDE rules; their declaration and instruction source positions are retained in DWARF line output. Bodies needing variable frame locations retain their original emitter.

The existing `--stats` line reports `device_leaf_cpu`, `device_leaf_gpu` and `device_leaf_fallbacks` for this stage. Functions never considered by this replacement, such as special thunk paths, are not presented as GPU-generated functions. These are execution-path counters, not performance results.

## Source registration and tests

Root build registration includes `gpu_compile/lowir_leaf_codegen.cpp` and `gpu_compile/native_leaf_adapter.cpp` as isolated C++17 helper objects, including the `CXC_GPU_CUDA` variants for a CUDA native build. The ordinary target writer and LowIR/native source closures remain shared.

`dev/tests/gpu_native_leaf_object_unit.cpp` constructs real LowIR with `FunctionBuilder`. Its cases cover fixed constant and binary code in a real ObjectFile, weak/hidden/COMDAT identity, source rows and unwind sections, normal ELF/Mach-O serialization entries, the unchanged default CPU route, unsupported-body fallback, target limitations and explicit GPU-unavailable behavior. Conditional CUDA cases require an available device when a caller later runs them.

No build, compiler, application, unit test or generated machine code was executed while implementing this stage. No hash checking, cross-review, baseline or performance work was performed.
