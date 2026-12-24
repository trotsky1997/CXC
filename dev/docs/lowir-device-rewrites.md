# Native LowIR device-backed edits

The native program's literal-fold entry now performs three concrete edits, in
order: independent integer literal folding, one unused-value sweep, and known
conditional-branch rewriting. The existing opt-in `--compile-device=auto` / `gpu`
optimized-native path calls this entry before the ordinary optimizer. The same
public entry accepts `Device::cpu`; automatic mode uses the existing backend
fallback policy. The source build does not require CUDA for the CPU implementation.

`rewrite_lowir_dead_values` lowers the placed body with `lower_use_def`, resolves
the actual use index through `build_use_def(..., Device)`, and reads `use_offsets`
by defining-instruction position. Only zero-use results with no flags and a
whitelisted nontrapping operation are selected: Const, Copy, Addr, and integer
Add/Sub/Mul/And/Or/Xor. Loads, calls, allocation, division, shifts, Phi, Select and
floating arithmetic remain. Selection uses one snapshot; deleting a consumer
does not recursively delete its producer in the same invocation. The edit calls
the optimizer's `opt::unlink_after`, preserving stable instruction/temp ids and
the existing debug records while maintaining the real block links.

`rewrite_lowir_known_branches` uses ordinary `constprop_lowir` followed by
`lowir_feasible_cfg` with the selected execution device. Only a disproven edge
from a real placed Branch terminator is used. Both destinations must be distinct
real blocks, the branch must be unflagged, and the removed destination must have
no Phi instructions. An accepted Branch becomes a Jump to its surviving target
in place. The instruction id, location, next link, block layout and other
instructions remain. A retained destination may have Phi inputs because its
predecessor edge still exists. No unreachable block or Phi operand is removed.
Unknown conditions, shared targets, flagged branches and indirect CFGs are kept.
A propagation round limit also keeps the body without claiming a rewrite.

Each transform stages its decisions before editing. A lowering/backend/analysis
error reports a failure without a partial edit from that transform. This does not
make the whole three-stage program entry transactional: an earlier successful
stage may already have changed the program when a later stage reports failure.

`NativeLiteralFoldRun` retains literal counts and reports separate removed dead
values, retained unused definitions, rewritten/skipped branches, and propagation
limits. Its CPU/GPU/fallback batch counts include the actual invoked stages;
`--stats` prints these counts from the normal toolchain entry.

The native source list and SDK `libcxc` package include these implementations and
the reused analysis closure. The standalone advisory stage tool remains free of
optimizer dependencies. The two explicit build-only unit entries under
`cxc-gpu-stage-unit-build` use real FunctionBuilder-created programs and the native
engine closure. They cover link maintenance, cross-block uses, flags/traps/calls,
single-snapshot behavior, constants/unknown branches, source locations, both Phi
edge cases, bounds, unavailable GPU and automatic fallback, and the real program
report. Only source and build registration were written; nothing was compiled or
executed for this delivery.
