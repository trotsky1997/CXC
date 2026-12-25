#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S02-r3 Native structural AST parser depth/work, source positions, fail-closed gate."""
import argparse
import json
from pathlib import Path
import re
import resource
import subprocess
import tempfile

STATEMENTS = 2048
VALID_DEPTH = 64
REJECT_DEPTH = 16384
STACK_BYTES = 2 * 1024 * 1024


def cap_child_stack():
    # Per-child process only. The parser computes its own budget as half
    # this real RLIMIT_STACK; do not change the machine's stack limit.
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    if hard != resource.RLIM_INFINITY and hard < STACK_BYTES:
        raise RuntimeError("hard stack limit does not admit the test's 2 MiB process")
    resource.setrlimit(resource.RLIMIT_STACK, (STACK_BYTES, hard))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    audit = parser.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace", type=Path)
    audit.add_argument("--without-process-audit", action="store_true")
    parser.add_argument("--audit-log", type=Path)
    args = parser.parse_args()
    cxc = args.compiler.resolve()
    tracer = args.strace.resolve() if args.strace else None
    if args.audit_log and not tracer:
        parser.error("--audit-log requires --strace")
    audit_log = args.audit_log.resolve() if args.audit_log else None
    if audit_log:
        audit_log.write_text("")
    native = [str(cxc), "--backend=native", "--compile-device=cpu",
              "--target=linux", "-std=c++23", "-nostdinc"]
    ast = [str(cxc), "emit", "ast", *native[1:], "--stats"]
    exec_count = 0

    with tempfile.TemporaryDirectory(prefix="cxc-s02-r3-ast-boundary-") as tmp:
        work = Path(tmp)

        def run(label, argv, error=None, capped=False):
            nonlocal exec_count
            logfile = work / (label + ".exec")
            command = ([str(tracer), "-f", "-qq", "-s", "512", "-e",
                        "trace=execve,execveat", "-o", str(logfile), "--", *argv]
                       if tracer else argv)
            proc = subprocess.run(command, cwd=work, capture_output=True,
                                  text=True, timeout=75,
                                  preexec_fn=cap_child_stack if capped else None)
            paths = []
            if tracer:
                trace = logfile.read_text()
                if audit_log:
                    with audit_log.open("a") as retained:
                        retained.write(f"=== {label} ===\n{trace}\n")
                calls = re.findall(r'execve\(("(?:[^"\\]|\\.)*"),', trace)
                paths = [json.loads(call) for call in calls]
                assert paths and all(Path(p).resolve() == cxc for p in paths), (label, trace)
                assert "execveat(" not in trace, (label, trace)
                exec_count += len(paths)
            if error is None:
                assert proc.returncode == 0, (label, proc.returncode, proc.stdout, proc.stderr)
            else:
                # A resource failure must be a diagnostic rejection, never
                # an uncaught signal; only assert source-located real errors.
                assert 0 < proc.returncode < 126 and re.search(error, proc.stderr), (
                    label, proc.returncode, proc.stdout, proc.stderr
                )
                print(f"{label}: observed diagnostic: " + next(
                    line for line in proc.stderr.splitlines() if re.search(error, line)), flush=True)
            print(f"{label}: compiler_rc={proc.returncode}, exec_audit="
                  f"{len(paths) if tracer else 'not-observed'}", flush=True)
            return proc

        def stats(label, proc):
            rows = [row for row in proc.stderr.splitlines() if row.startswith("cppgm stats ")]
            assert len(rows) == 1, (label, proc.stderr)
            values = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            counters = {key: int(values[key]) for key in (
                "tokens", "peak_window", "checkpoints", "rewinds", "peak_nesting",
                "syntax_arena_bytes", "peak_rss_kb")}
            assert counters["tokens"] > 0 and counters["peak_window"] > 0
            assert 0 <= counters["rewinds"] <= counters["checkpoints"]
            assert counters["peak_nesting"] > 0 and counters["syntax_arena_bytes"] > 0
            print(f"{label} AST counters: " + " ".join(f"{k}={v}" for k, v in counters.items()), flush=True)
            return counters

        # Existing PA5 100-binary-precedence source expression repeated as a
        # fixed structural workload (not a runtime arithmetic program).
        original = Path(__file__).resolve().parents[2] / "pa5/tests/general/100-binary-precedence.t"
        expression = original.read_text().splitlines()[1].strip()
        assert expression == "x + y * z + w;"
        (work / "flat.cpp").write_text(
            "void precedence(int x,int y,int z,int w) {\n"
            + (f"  {expression}\n" * STATEMENTS) + "}\n")
        flat = run("flat-structure", ast + ["flat.cpp", "-o", "flat.ast"], capped=True)
        counters = stats("flat-structure", flat)
        tree = (work / "flat.ast").read_text()
        assert tree.count("expression-statement") == STATEMENTS
        assert tree.count("binary-expression OP_PLUS:+") == 2 * STATEMENTS
        assert tree.count("binary-expression OP_STAR:*") == STATEMENTS
        # Check the actual ordered precedence tree, not merely marker presence.
        subtree = (
            "      expression-statement\n"
            "        binary-expression OP_PLUS:+\n"
            "          binary-expression OP_PLUS:+\n"
            "            id-expression x\n"
            "            binary-expression OP_STAR:*\n"
            "              id-expression y\n"
            "              id-expression z\n"
            "          id-expression w\n"
        )
        assert tree.count(subtree) == STATEMENTS
        # This input has eight tokens per statement, one small declaration,
        # and no macro expansion. The bounded work is based on this supplied
        # workload, not time or previous compiler baseline.
        assert 8 * STATEMENTS <= counters["tokens"] <= 8 * STATEMENTS + 256, counters
        assert counters["checkpoints"] <= 24 * STATEMENTS + 256, counters
        assert counters["peak_window"] <= counters["tokens"], counters

        def nested(name, count):
            (work / name).write_text(
                "int nested(int x) { return " + "(" * count + "x" + ")" * count + "; }\n")

        # Parenthesized operands are part of the existing PA5 expression
        # grammar. Small legal nesting proves the guard is not reject-all.
        nested("depth-ok.cpp", VALID_DEPTH)
        nested("depth-over.cpp", REJECT_DEPTH)
        good = run("depth-valid", ast + ["depth-ok.cpp", "-o", "preserved.ast"], capped=True)
        depth = stats("depth-valid", good)
        preserved = work / "preserved.ast"
        before = preserved.read_bytes()
        assert before.count(b"parenthesized-expression") == VALID_DEPTH
        assert depth["peak_nesting"] >= VALID_DEPTH
        # The first TU is valid. Reject the subsequent resource-exhausting
        # TU without publishing any prefix or replacing a valid AST.
        for artifact in ("fresh.ast", "preserved.ast"):
            run("depth-limit-" + artifact.split(".")[0],
                ast + ["depth-ok.cpp", "depth-over.cpp", "-o", artifact],
                error=r"depth-over\.cpp:1:\d+: constructs nested too deeply", capped=True)
            assert not (work / "fresh.ast").exists()
            assert preserved.read_bytes() == before

        # S02 AST exposes grammar shape, while the parser's own diagnostics
        # expose start file/line/column. No semantic editor-facts or BMI is
        # used to invent a span endpoint.
        bad = "int broken() { return (1 + ); }"
        column = bad.index(");", bad.index("return")) + 1
        (work / "broken.hpp").write_text("\n\n" + bad + "\n")
        (work / "include.cpp").write_text('#include "broken.hpp"\n')
        run("header-syntax-location", ast + ["include.cpp", "-o", "header.ast"],
            error=rf"broken\.hpp:3:{column}: syntax error")
        assert not (work / "header.ast").exists()
        (work / "remap.cpp").write_text('#line 73 "virtual-structure.cpp"\n' + bad + "\n")
        run("presumed-syntax-location", ast + ["remap.cpp", "-o", "remap.ast"],
            error=rf"virtual-structure\.cpp:73:{column}: syntax error")
        assert not (work / "remap.ast").exists()

        # Goto/label are real, structurally legal syntax from PA5
        # 100-switch-try but outside this narrow local-safety proof.
        (work / "unsupported.cpp").write_text(
            "int f() {\n  goto done;\n  done: return 42;\n}\n")
        run("unsupported-structural-view", ast + ["unsupported.cpp", "-o", "unsupported.ast"])
        view = (work / "unsupported.ast").read_text()
        assert "goto-statement done" in view and "labeled-statement done" in view
        run("unsupported-strict", native + ["--strict", "-c", "unsupported.cpp", "-o", "unsupported.o"],
            error=r"unsupported\.cpp:2:3 .*\[CXN0001\].*statement outside native .*scope coverage")
        assert not (work / "unsupported.o").exists()
        print(f"S02_NATIVE_AST_BOUNDARY_TRACE_PASS expr_statements={STATEMENTS} "
              f"valid_depth={VALID_DEPTH} rejected_depth={REJECT_DEPTH} "
              f"child_stack_bytes={STACK_BYTES} precise_source_locations=3 "
              f"resource_transactions=2 exec_audit={'passed' if tracer else 'not-observed'} "
              f"observed_cxc_execs={exec_count if tracer else 'n/a'}", flush=True)


if __name__ == "__main__":
    main()
