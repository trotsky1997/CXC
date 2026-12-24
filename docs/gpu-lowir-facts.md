# Read-only LowIR GPU-stage facts

`cxc-gpu-stage lowir-facts INPUT.lowir` now reads the normal LowIR text format using the existing `lowir::read_program_text` entry and exports facts for each current function definition. The source reader preserves its ordinary syntax/structural error reporting. This command does not create another source language parser and does not change the compiler optimizer.

```sh
# Commands for a future caller with a built stage tool
./dev/cxc-gpu-stage lowir-facts --device cpu program.lowir
./dev/cxc-gpu-stage lowir-facts --device auto --max-rounds 4096 program.lowir
```

The input can be a normal LowIR file produced by the existing source `-S -emit-lowir` path. This first entry consumes serialized LowIR; direct C/C++ source analysis remains in the normal compiler frontend rather than a duplicate frontend inside the stage tool. No command shown here was executed during implementation.

## Actual library and stage flow

`gpu_compile/lowir_facts.hpp/.cpp` provides:

```cpp
LowirFacts analyze_lowir_facts(const lowir::Program&, Device, uint32_t maximum_rounds);
bool write_lowir_facts_json(std::ostream&, const LowirFacts&, const std::string& input_name);
```

It consumes the existing LowIR CFG, use-def, literal-fold and type-column helpers. The data flow is:

1. FunctionBody layout becomes dense CFG nodes, retaining original BlockIds; the actual reachability stage computes the reachable set from the entry.
2. LowIR temporary operands become an instruction-indexed use-def input; the actual CPU/CUDA owner lookup and CSR stage compute uses. Original InstIds and parameter TempIds remain in the output.
3. Supported independent integer-literal binary operations become fold inputs; the actual CPU/CUDA stage supplies FoldStatus and optional values.
4. Temporary, slot, parameter and function-result types become explicit columns, preserving source table/index and defining instruction ids.

CFG and operand extraction are CPU work. Reachability, use-def and literal folding honor the requested stage device. Type-column extraction is explicitly `cpuOnly`; it is not presented as GPU type inference. I64 is exported with neutral signedness, while signed/unsigned operations determine their folding interpretation.

## Identity, status and fallback

The CLI result has `schema: "cxc.gpu-stage.v1"`, `stage: "lowir-facts"` and a dedicated `factsSchema` version. Each function owns its SymbolId, name, object spelling, signature and available declaration source position. Dense block/instruction tables include the mapping back to the original LowIR ids. Parameter uses are distinguished from genuinely unresolved values.

Each computed stage reports requested device, actual device, whether dispatch was attempted, whether facts completed, and whether automatic dispatch selected a CPU fallback. Empty work reports `empty` and no device execution. Extraction that cannot represent a body reports `unsupported`, such as an indirect-jump CFG; the other independent facts can still be exported. A device failure or non-convergent reachability reports an error and makes command status nonzero. Partial unsupported coverage makes `complete` false while preserving successfully computed facts.

Literal results retain `folded`, `invalid` or `overflow` and use null when no value is available. Nonliteral/unsupported operations are listed as skipped instruction ids. Instructions with stronger flags, such as nowrap or exact, are conservatively skipped because the scalar batch input does not carry those contracts. Integer columns report query support per row rather than inventing integer types for pointers, objects or unsupported widths.

`optimizationChanged` is always false: the API takes a const Program, exports owning facts and never rewrites a temporary, instruction, literal or control-flow edge. These are analysis results for subsequent compiler development, not a new optimization pass or a claim that all compiler phases execute on the GPU.

## Build and unit source registration

The independent stage product needs `lowir_cfg.cpp`, `lowir_use_def.cpp`, `lowir_fold.cpp`, `lowir_type_columns.cpp` and `lowir_facts.cpp`, plus the normal LowIR reader closure. All facts aggregation stays in the C++17 stage closure. The root build registration owns these source additions and CPU/CUDA isolation.

`dev/tests/gpu_lowir_facts_unit.cpp` constructs actual FunctionBody instances with FunctionBuilder. It covers branch reachability and an unreachable block, parameter provenance, a convergence limit, literal values and invalid division, neutral I64 types, skipped nonliteral operations, unsupported indirect CFG and an explicit GPU-unavailable path. It also checks that exported analysis leaves the source binary operation intact.

`dev/tests/gpu_lowir_facts_cli.py` contains six fixed-input cases through the actual reader/CLI. Fixtures live in `dev/tests/fixtures/gpu-facts`. CUDA-mode cases require an available CUDA product/device when a caller later runs them.

No build, compiler, product, test runner, CUDA kernel, hash check, validation script, cross-review, baseline or benchmark was executed while adding this stage.
