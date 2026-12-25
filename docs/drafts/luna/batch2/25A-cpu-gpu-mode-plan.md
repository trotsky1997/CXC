# 25A: CPU/GPU mode planning contract

Status: reader-facing contract draft; no native build or runtime result is
claimed here.

## Existing planning surface

The native driver accepts exactly these compile-device descriptors:

| descriptor | meaning in the existing plan output |
| --- | --- |
| `cpu` | request CPU stages; `compileDevicePath` is `native-cpu` and `compileDeviceStages` is empty |
| `gpu` | request GPU-capable stages; the plan lists the GPU stage names |
| `auto` | request automatic selection; the plan lists the GPU-capable stage names |

Use `--print-plan --json` with a source path and `-c`. The resulting JSON is
the observable planning state. The stable fields exercised by the companion
fixture are `compileDeviceRequested`, `compileDevicePath`, and
`compileDeviceStages`; the `argv` field retains the explicit device option.

Example request (not executed for this draft):

```sh
./dev/cppgm --backend=native --compile-device=cpu --print-plan --json sample.cpp -c
```

An unknown descriptor is rejected as a driver error; it is not silently
treated as CPU or GPU. The accepted spelling is therefore deliberately
closed: `cpu`, `gpu`, or `auto`.

## Scope and blocker

This repository has no separate public metadata schema for enumerating device
capabilities or describing arbitrary CPU/GPU descriptors. Such a schema would
be a new API and is out of scope for this fixture. The contract records only
the existing plan JSON and the existing invalid-value diagnostic boundary.

No GPU availability, CUDA build, binary output, or execution is implied by a
successful plan query.


## Actual scoped cloud acceptance

Actual unchanged fixture exit0: native driver --print-plan --json for cpu/gpu/auto each exit0 with exact requested mode and CPU or documented stages, unknown descriptor exit2. This was plan-only, not actual GPU allocation, compilation, linking or execution. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
