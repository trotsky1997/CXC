# Luna batch 2 / 03B — typed facts and LowIR contract draft

Status: source-ready, native verification pending. This is a narrow reader-facing
contract for the existing CXC compile-facts producer; it does not define a Luna
API, infer semantic meaning, or claim that a runtime executable exists.

## Observable contract

For a real native CPU compile with `-fsyntax-only --compile-facts FILE`, the
reader may observe a JSON object whose `factsSchema` is
`cxc.lowir-facts.v1`. The file is a typed-analysis sidecar associated with the
source compilation. It is not LowIR text, a runtime result, or proof that every
source construct was understood. Fields absent from the producer, unsupported
constructs, and unresolved analyses remain unknown; a reader must not convert
absence into `false` or a safety claim.

Positive control: a small function returning an integer literal should produce
successful native compilation, a facts file, the schema marker, and a function
row naming `answer`. Negative control: an undeclared identifier should produce
nonzero compilation, diagnostics, and no accepted positive facts result. The
negative source must not be executed.

The exact source-ready probe and assertions are in
`tests/luna_b2_03b_typed_facts_lowir.py`. It invokes the supplied compiler as a
real process and checks only bytes and JSON fields actually returned. It does
not mock CXC, fabricate a facts file, link an executable, or claim runtime
behavior.

## Pending verification

Run only when an actual native CXC executable is available:

```sh
python3 tests/luna_b2_03b_typed_facts_lowir.py --compiler /absolute/path/to/cxc
```

Current status is pending because no native/public executable was supplied in
this task. No compilation or execution test has been run, so schema presence,
function-row spelling, diagnostic wording, and artifact cleanup remain
unverified observations rather than completed claims.


## Actual scoped cloud acceptance

Actual unchanged fixture exit0: native CPU syntax-only compiler generated cxc.lowir-facts.v1 containing answer (raw original fact report retained); undeclared name negative exit1 with no facts artifact. Script's previous source-ready literal log label does not change actual exit evidence. Narrow producer format/emission only, not full typed LowIR semantic validity. Original fixture assertions unchanged. Actual subprocess argv, stdout/stderr and available owned report/map artifacts captured separately by observational tests/luna_b2_trace_runner.py, forwarding real compiler actions without substitution.
