# CXC LowIR and retained GPU stage materials

The optional stage tool operates on explicit local compiler inputs, using `cpu`, `gpu` or `auto` execution. Target ISA remains an independent property of the input.

- `cxc-gpu-stage lowir-facts --device cpu INPUT` reports original LowIR block/temp identities, CFG, reachability, dominance, use-def, literal folds, local initialization and live-in/live-out temporary sets. Liveness dispatches backwards union dataflow through the same CPU/CUDA stage; phi input values are attached to their incoming edges. The stage uses up to 64 words of 64 temp IDs per function. Unsupported indirect or exceptional control paths have an explicit stage status.
- `cxc-gpu-stage link-symbols --device cpu INPUT` accepts explicit decimal candidate rows: name ID, object ID, symbol ID, binding (strong/weak/common/undefined), weak reference (0/1), size, alignment. It returns actual selected/conflicting candidate indexes and common allocation facts.
- `cxc-gpu-stage resident-session --device cpu INPUT` executes a retained-material script. For example:

```text
budget 1024
put 1 1 696e7420783b
info 1
classify 1 1
read 1 1 0 3
put 1 2 696e7420793b
drop 1
close
```

Material ID and generation are supplied by the caller. The session owns its buffer, respects its budget, and replacement requires a newer generation. Classification reports allocation device, actual execution device and host copy. `cancel` and `clear-cancel` change the session's cancellation state before subsequent operations. The script only operates on its explicit material bytes and owning session.

The LowIR stages provide compiler facts and local candidate resolution. They do not rewrite the program. Native object/linker use is separately integrated in its normal compiler paths. Source, unit tests and CLI test sources are included.

Normal CXC native compilation forwards the explicit execution-device choice to target object generation and native link relocation. JSON compilation reports distinguish the requested device from observed native leaf/link counts. When telemetry does not produce observations, the report status remains unreported. Hosted compiler execution reports its CPU path.
