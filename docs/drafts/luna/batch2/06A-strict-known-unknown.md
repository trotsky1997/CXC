# 06A Strict known/unknown diagnostics contract (draft)

Status: source-ready, pending a real native/public executable.

## Contract

Strict diagnostics may claim a violation only when the supported analysis has
an exact typed witness. A known-safe-looking source is not a proof merely
because compilation succeeds. An unknown alias, missing fact, incomplete CFG,
or unsupported address/lifetime shape remains `unknown`/`unsupported` and
must not be converted into either a clean safety guarantee or a fabricated
diagnostic. This is the same fail-closed boundary used by the existing native
strict lifetime policy: `proven_violation` is distinct from `unsupported`, and
both leave the guarantee false.

## Fixture matrix

`tests/luna_b2_06a_strict_known_unknown.py` supplies three source controls:

* `known_safe`: a local value is initialized before its ordinary read. The
  observable state is the native compiler's exit status, stdout, stderr, and
  Strict report (if emitted); no executable is run.
* `known_violation`: a local is read before initialization. This is a
  compile-only negative; its source must never be executed.
* `unknown_pointer`: a value reached through an external pointer is an
  unsupported/unknown control, not a proven violation and not a clean proof.

The runner accepts the native executable through `--cxc`; it refuses to
pretend that the fixture passed when that executable is absent. The expected
diagnostic identifier is intentionally not hard-coded because the current
implementation does not expose a public 06A policy identifier for every
unknown form.

## Pending command

After a public native CXC executable is available, run:

```sh
python3 tests/luna_b2_06a_strict_known_unknown.py --cxc /path/to/cxc
```

This command has not been run in this worktree. No runtime or whole-Strict
claim follows until its real compiler outputs are reviewed.


## Actual scoped cloud acceptance

Actual unchanged original fixture FAILED exit1: known_safe compiler invocation returned exit2, 'the strict C++ subset needs the CXC hosted C++ frontend'. No safety report produced, known_violation and unknown_pointer were not reached. Real hosted Strict route/producer remains prerequisite. Do not weaken flags or infer Strict result. This row stays open. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
