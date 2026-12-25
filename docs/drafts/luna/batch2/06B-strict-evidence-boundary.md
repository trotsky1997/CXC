# Luna batch 2 / 06B: strict evidence boundary

## Contract

This fixture records only a source-facing compile boundary. A positive source
must be accepted by a real native compiler and leave an object file. The
negative control must be rejected. Neither result is runtime evidence, a
proof of Strict acceptance, or a whole-language safety claim.

The positive source uses `<cstdint>` and a constant expression so the
observable result is limited to translation and object creation. The negative
control has a genuine syntax error; it is not a simulated diagnostic.

## Implementation boundary

The inspected 06B implementation is the formal Strict model (`formal/Strict`)
and its documented evidence assumptions. No implemented C++ reader-facing API
was found that exposes a strict-evidence query or a typed evidence report.
This fixture therefore does not invent such an API. Correspondence from the
formal model to C++ source extraction remains blocked and is not asserted
here.

## Pending command

From the repository root, after a real native compiler exists, run:

```sh
python3 tests/luna_b2_06b_strict_evidence_boundary.py --compiler dev/cppgm
```

The runner performs compile-only invocations (`-c`) and checks the resulting
object path. If `dev/cppgm` is absent, it reports the exact pending reason and
does not substitute another executable, mock, or fabricated result.


## Actual scoped cloud acceptance

Actual unchanged fixture exit0: ordinary -c positive compiled nonempty object; syntax-error negative rejected exit1. No object executed and no Strict evidence API queried; this validates only compile-only ordinary boundary, not Strict/Lean safety proof. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
