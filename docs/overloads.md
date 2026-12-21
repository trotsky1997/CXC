# Overload evidence in CXC

Run `cxc --version --json` to check the `overloadReport` field. A hosted frontend with `cxc.overload.v1` can record the work it did for a single translation unit.

```sh
cxc -std=c++29 -fsyntax-only example.cpp -fcx-overload-report=choices.jsonl --json
```

Keep the process exit status. An ambiguous call or a call to a deleted function can leave useful evidence in the report. Diagnostics and lookup use separate streams. Choose distinct paths when also using `-fcx-diagnostic-facts=FILE`. Give each compiler process its own destination and one C++ input. Output paths are opened for writing.

The report consists of UTF-8 JSON lines. Every row carries `schema = "cxc.overload.v1"`. Event numbers start at one. A final `{"schema":"cxc.overload.v1","kind":"end","events":0}` is the complete report for a translation unit without observed calls. Consumers must check the trailer, the count, the event sequence and the exit status.

## What the records mean

| Kind | Contents | Scope |
| --- | --- | --- |
| `lookup` | `ordinary`, `combined` and `searched` | The ordinary overload set and result after argument-dependent lookup. Searched scopes may contribute no declaration. |
| `resolution` | `outcome`, `callKind` and `candidates` | A named function or member call that reached overload ranking. The active candidate arena supplies conversion sequences and recorded reasons. |

The two events can have different source positions and can occur independently. `location` is an expansion point with a one-based line and byte column when available. `instantiations` and `inFunction` give context. A signature is a description, so consumers should also compare declaration provenance. Recompiling with a different compiler or moving a declaration can change that description.

- `outcome` is `selected`, `no-viable-candidate` or `ambiguous`. Exactly one candidate has `selected = true` in the first case. Selecting a deleted or inaccessible function can still lead to an ill-formed program.
- `viability` is `viable`, `extension` or `rejected`. A losing viable overload remains viable. A recorded `reason` can describe arity, conversion, constraints, template unification or a compiler shortcut. A skipped template is marked `ignored` when the frontend supplies that reason. Template unification may fail at different stages, including substitution.
- `conversions[].slot` is a zero-based slot in the backend conversion array. An implicit object can occupy a slot. Stored ranks are useful for inspection. Additional language rules may decide a tie. Incomplete conversion arrays for rejected candidates are never traversed.

The observer reads active compiler data before the conversion arena expires. It does not force hidden modules to load, re-run substitution or start a new candidate tournament. The set is scoped to actual backend work. System-header call sites, tentative module lookup, deferred expressions and specialized operator paths may have no event. Generic code can produce several events at the same location. Keep each event when grouping by source position.

## Regression check

```sh
python3 -I sdk/tests/overloads.py --cxc /path/to/cxc --work out/overload --json out/report.json
```

The suite checks successful and failing C++23 and C++29 programs. It compares original standard streams, exit status, typed diagnostic bytes and every successful object file with recording on and off. It includes a hidden friend, a losing standard conversion, a winner moved to the front of the candidate list, a missing ADL result, two ambiguous calls, template deduction, standard library use, an empty report and output errors.
