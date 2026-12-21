#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build the Lean rules, audit proofs, and compare generated ISO C++ with CXC."""
import argparse
import concurrent.futures as cf
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

FORMAL = Path(__file__).resolve().parents[3] / "formal"


def command(args, cwd, *, check=False, stdin=None):
    return subprocess.run(args, cwd=cwd, text=True, encoding="utf-8",
                          errors="replace", capture_output=True, timeout=300, check=check, input=stdin)


def replay(samples):
    """Use the public wire format. A mixed stream must signal rejection."""
    cli = ["lake", "env", "lean", "--run", "Check.lean", "-"]
    queries = [row["query"] for row in samples]
    malformed_state = {"phase": "empty", "extent": 1, "readers": [0], "writer": 1}
    queries.append({"initial": [malformed_state], "mode": "strict", "program": "skip"})
    run = command(cli, FORMAL, stdin="".join(json.dumps(q) + "\n" for q in queries))
    expected = [{"accept": row["accept"]} for row in samples] + [{"accept": False}]
    if run.returncode != 1 or [json.loads(x) for x in run.stdout.splitlines()] != expected:
        raise ValueError("typed replay disagrees with the model: " + run.stderr)
    unknown = dict(queries[0], grants=["ffi"])
    bad = command(cli, FORMAL, stdin=json.dumps(unknown))
    if bad.returncode != 2 or bad.stdout or "Malformed query" not in bad.stderr:
        raise ValueError("unexpected field was not rejected by the query decoder")


def model():
    for args in (["lake", "build"], ["lake", "env", "lean", "Audit.lean"],
                 ["lake", "env", "lean", "--run", "Explore.lean"]):
        run = command(args, FORMAL, check=True)
        print(run.stdout.strip(), flush=True)
    result = command(["lake", "env", "lean", "--run", "Cases.lean"], FORMAL, check=True)
    samples = [json.loads(line) for line in result.stdout.splitlines()]
    if not samples or len({s["name"] for s in samples}) != len(samples):
        raise ValueError("missing or duplicate test names")
    if {s["accept"] for s in samples} != {False, True}:
        raise ValueError("need both positive and negative tests")
    replay(samples)
    return samples


def inspect_report(events, case, cxc):
    """A GCC diagnostic can fail a TU without raising the safety error count."""
    if len(events) < 2:
        return "missing policy or summary"
    policy, summary = events[0], events[-1]
    expected_mode = {"strict": 1, "verified": 2}[case["mode"]]
    if (policy.get("kind") != "policy" or policy.get("version") != 1
            or policy.get("mode") != expected_mode
            or policy.get("portable") is not case["portable"]):
        return "wrong translation-unit policy"
    if summary.get("kind") != "summary" or "errors" not in summary:
        return "incomplete report"
    if any(e.get("kind") in ("policy", "summary") for e in events[1:-1]):
        return "more than one translation unit in report"
    grants = [e.get("category") for e in events if e.get("kind") == "block"]
    if grants != case["grants"] or summary.get("unsafe") != len(grants):
        return "unexpected grant audit"
    if cxc.returncode < 0 or "internal compiler error" in cxc.stderr.lower():
        return "compiler failure"
    if case["accept"]:
        if cxc.returncode or summary["errors"] or summary.get("functions", 0) < 1:
            return "unexpected rejection"
        return ""
    if cxc.returncode == 0:
        return "unexpected acceptance"
    expected = case["code"]
    if expected.startswith("-W"):
        return "" if f"[{expected}]" in cxc.stderr else "missing conversion diagnostic"
    codes = {e["code"] for e in events
             if e.get("kind") == "diagnostic" and e.get("severity") == "error"}
    return "" if summary["errors"] > 0 and expected in codes else "wrong safety diagnostic"


def evaluate(index, case, folder, args):
    directory = folder / f"{index:03}"
    directory.mkdir()
    name = directory / "case.cpp"
    name.write_text(case["source"], encoding="utf-8")
    standard = "-std=c++" + str(case.get("edition", 23))
    iso = command([args.iso_cxx, standard, "-pedantic-errors", "-Wno-attributes",
                   "-fsyntax-only", name.name], directory)
    flags = [args.cxc, standard, "--" + case["mode"], "-fcx-unsafe-categories",
             "-fdiagnostics-color=never", "-fsyntax-only", "--safety-report=events.jsonl"]
    if case["portable"]:
        flags.append("--portable")
    cxc = command([*flags, name.name], directory)
    report = directory / "events.jsonl"
    events = ([json.loads(row) for row in report.read_bytes().splitlines()]
              if report.is_file() else [])
    error = "ISO syntax failure" if iso.returncode else inspect_report(events, case, cxc)
    row = dict(case, iso=iso.returncode, cxc=cxc.returncode, ok=not error, events=events)
    if error:
        row.update(reason=error, stderr=iso.stderr + cxc.stderr)
        print("FAILED", case["name"], error, row["stderr"][:1200], file=sys.stderr)
    return row


def executable(value):
    path = shutil.which(value)
    if not path:
        raise argparse.ArgumentTypeError(f"cannot find executable {value}")
    return os.path.abspath(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--cxc", type=executable, help="path to a hosted CXC driver")
    mode.add_argument("--model-only", action="store_true", help="skip both C++ frontends")
    parser.add_argument("--storage", action="store_true",
                        help="also compare C++23 view origins and field projections")
    parser.add_argument("--transport", action="store_true",
                        help="also compare C++23 callback snapshots and task transfers")
    parser.add_argument("--address", action="store_true",
                        help="also compare C++23 constant address probes")
    parser.add_argument("--optional-ref", action="store_true",
                        help="also compare C++26 reference optional operations")
    parser.add_argument("--iso-cxx", default="g++", help="GCC or Clang for ISO syntax checking")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--json", type=Path, help="save decisions, C++ sources and reports")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    rows = model()
    matrices = [(args.storage, "Storage", 33), (args.transport, "Transport", 24),
                (args.address, "Address", 20), (args.optional_ref, "OptionalRef", 58)]
    for option, module, count in matrices:
        if not option:
            continue
        cases = command(["lake", "env", "lean", "--run", module+"Cases.lean"], FORMAL, check=True)
        extra = [json.loads(line) for line in cases.stdout.splitlines()]
        if len(extra) != count or len({row["name"] for row in extra}) != count:
            raise ValueError("incomplete " + module + " test matrix")
        rows.extend(extra)
    if args.cxc:
        args.iso_cxx = executable(args.iso_cxx)
        with tempfile.TemporaryDirectory(prefix="CXC proofs ") as tmp:
            with cf.ThreadPoolExecutor(max_workers=args.jobs) as pool:
                futures = [pool.submit(evaluate, i, case, Path(tmp), args)
                           for i, case in enumerate(rows)]
                rows = [f.result() for f in futures]
    passed = sum(r.get("ok", True) for r in rows)
    accepted = sum(r["accept"] for r in rows)
    print(f"{passed}/{len(rows)} tests passed, {accepted} accepted, {len(rows)-accepted} rejected")
    if args.json:
        result = dict(schema="cxc.strict.proof-tests.v1", modelOnly=args.model_only,
                      passed=passed, total=len(rows), tests=rows)
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return int(passed != len(rows))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as error:
        print(error.stdout, error.stderr, file=sys.stderr)
        sys.exit(error.returncode)
