# Compiler execution-device stages

`--compile-device=cpu|gpu|auto` selects where an implemented compiler stage
executes. It does not select the target program's instruction set. The normal
`--target`, data-model, ABI and object-writer options continue to select the
compiled program's target independently.

The current native CXC integration consumes the byte-classification stage in
its actual streaming preprocessing lexer. Classification supplies the physical
ASCII identifier, decimal-digit and whitespace runs. The existing native
translation reader continues to handle UTF-8, universal character names,
trigraphs, physical line splices, comments and literal grammar. Source offsets
remain offsets in the same SourceBuffer image.

## Build entries

The default compiler/tool build stays CPU-only and needs no CUDA installation.
An independent CPU-only stage entry is available through:

```sh
make -C dev cxc-gpu-stage
dev/cxc-gpu-stage --capabilities
dev/cxc-gpu-stage classify --compile-device=cpu --tokens input.cpp
```

This component's current CLI stage is byte classification. Its JSON reports
the requested device, actual device, class counts and optionally each byte's
class/offset. The API also retains the flat flow stage; the CLI does not claim
that it has run a target program or the compiler's semantic pipeline.

CUDA builds are opt-in and require an explicit nvcc executable and execution
GPU architecture. For example, with locally installed compatible tools:

```sh
make -C dev cxc-gpu-stage-cuda \
  GPU_NVCC=/usr/local/cuda/bin/nvcc GPU_CUDA_ARCH=sm_86

make -C dev cxc-native-cuda \
  GPU_NVCC=/usr/local/cuda/bin/nvcc GPU_CUDA_ARCH=sm_86 \
  GPU_CUDA_ROOT=/usr/local/cuda
```

`GPU_CUDA_HOST_CXX` defaults to the selected `CPPGM_HOST_CXX`.
`GPU_CUDA_FLAGS`, `GPU_CUDA_LIBDIR` and `GPU_CUDA_LINK_FLAGS` configure a
different local installation. No build entry installs tools or probes a GPU.
The native CUDA helper uses its own object root and `cxc-cuda` output. Explicit
`CXC_GPU_CUDA=1` also selects a separate default CXC output and replaces only
the CPU dispatcher with its CUDA-backed dispatcher and kernel objects.

`dev/gpu_compile.mk` owns these rules. The shared native source set lists
`gpu_compile/stages` and `gpu_compile/stages_cpu`, so the preprocessing tools and
embedded CXC native frontend resolve the same CPU stage implementations.

## Native compiler use

```sh
dev/cxc --backend=native --compile-device=cpu -c input.cpp
dev/cxc --backend=native --compile-device=auto -c input.cpp
dev/cxc-cuda --backend=native --compile-device=gpu -c input.cpp
dev/cxc-cuda --backend=native --compile-device=gpu \
  --target=aarch64-linux -c input.cpp
dev/cxc --backend=native --compile-device=auto --print-plan --json input.cpp -c
```

CPU is the default. Its lexer uses the existing CPU path without allocating a
classification image. Native `auto` requests the available stage dispatcher:
a usable CUDA stage runs on the GPU; a CPU-only build or a failed CUDA request
uses the same CPU classifier and reports CPU as the used device at the stage
entry. Explicit `gpu` never silently falls back; an unavailable backend or
failed CUDA classification becomes a source-stage error.

`SourceLexOptions` carries the device through the driver, preprocessor and
SourceStack into PPLexerOptions. A physical source lexer owns the returned compact
byte classes and consumes them for its actual scans. Token-paste spellings stay
on the CPU; no owning preprocessing-token array, second parser or rendered-text
transport is introduced.

The hosted GNU frontend has no execution-device hook in this stage. Its default
and explicit CPU modes keep the normal hosted path. `auto` keeps that hosted
CPU path and the plan reports `compileDevicePath: "hosted-cpu"`; explicit GPU
requires the native backend. This does not bypass Strict/verified frontend
requirements or automatically switch a hosted request to a different language
frontend.

CXC plan reports contain `compileDeviceRequested`, `compileDevicePath`, the
declared `compileDeviceStages` and whether the binary has a CUDA stage built in.
Compilation reports retain the requested device/path. These fields describe the
selected path; they are not an assertion that every compiler phase ran on a GPU.

## Unit source and current scope

`make -C dev cxc-gpu-stage-unit-build` registers/builds the CPU stage, flat-IR,
scalar-codegen and lexer unit binaries without executing them. The lexer cases
exercise the actual classified identifier/digit/whitespace path, source offsets
across line splices, CPU macro-paste behavior and explicit GPU refusal in a
CPU-only build. CPU functions are implemented once in `stages_cpu.cpp`; the
CPU unit links those same functions.

`dev/tests/gpu_device_cli.py` contains five command cases for native device plans,
target independence, default CPU behavior, invalid options, actual stage class
output and CPU-only auto/GPU boundaries. Compiler calls in that suite are
`--print-plan` only. These test sources and build recipes were written without
running make, a compiler, CUDA, a test suite, a comparison or an audit.

Parser/sema, ordinary optimizer dataflow, general code generation and target
writers remain on their existing CPU paths. The experimental flat IR, flow
solver and scalar-codegen APIs are development components; their existence does
not make them the compiler's production AST/IR or a general GPU backend. No
speedup, whole-pipeline GPU execution or new target support is claimed here.

### Reports on the actual native compilation

`cxc --backend=native --compile-device=auto -fsyntax-only --emit-compile-facts=facts.json main.cpp` lowers the selected translation unit and writes the public cxc.lowir-facts.v1 report directly from the compiler's pre-optimization LowIR. A native -c or -S invocation accepts the same option and continues to produce its requested artifact. The report retains original source points, per-function initialization, pointer, control-flow and optimization facts, and stage-level device and fallback outcomes. A single source or compiled LowIR input is supported. The report also records incomplete or unsupported stages. The hosted C++ Strict frontend continues to own language-level rejection semantics.

CXLINT accepts the report with cx lint --typed-facts facts.json.

## Native semantic scope and material batches

The native editor facts path accepts `--compile-device=cpu|gpu|auto` for bounded lexical scope observations. The `scopeLookups` report exposes the requested device, actual device and unsupported scope flags. The selected semantic entity and the C++ lookup rules continue to come from the native frontend.

The resident dependency stage supports `derive-byte-classes result generation count (input generation)...` to concatenate explicit clean material inputs and execute the existing classification backend. A new result is owned by the dependency graph, and input replacement dirties its dependents. A separate `read id generation offset length` operation returns owned result bytes.

The x86-64 SysV native leaf path can encode bounded straight-line blocks of three or more register-only 32/64-bit integer operations using the CPU or CUDA encoder. Source offsets are retained for emitted operations. Unsupported memory/control-flow or spilling remains in the existing fallback path. The standalone leaf-encode stage also accepts the integer-block record format.

