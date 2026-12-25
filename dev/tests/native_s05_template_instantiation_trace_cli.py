#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S05 Native primary-template identity, body demand/reuse, and depth trace."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re
import resource
import subprocess
import tempfile
import time

REPEATS = 1024
STACK_BYTES = 8 * 1024 * 1024
DEPTH_LIMIT = 2048
CASES = (("i", "int", "IntAlias"),
         ("u", "unsigned int", "UnsignedAlias"),
         ("b", "bool", "BoolAlias"))
CALLS = REPEATS * len(CASES) * 4
CLASS_QUERIES = REPEATS * len(CASES)


def cap_child_stack():
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    if hard != resource.RLIM_INFINITY and hard < STACK_BYTES:
        raise RuntimeError("hard stack limit does not admit the test's 8 MiB process")
    resource.setrlimit(resource.RLIMIT_STACK, (STACK_BYTES, hard))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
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
    profile = [str(cxc), "emit", "semantics", "--backend=native", "--compile-device=cpu",
               "--target=linux", "-std=c++23", "-nostdinc", "--stats"]
    exec_count = 0

    with tempfile.TemporaryDirectory(prefix="cxc-s05-template-") as tmp:
        work = Path(tmp)

        def run(label, source, output, error=None):
            nonlocal exec_count
            logfile = work / (label + ".exec")
            argv = profile + [source, "-o", output]
            command = ([str(tracer), "-f", "-qq", "-s", "512", "-e",
                        "trace=execve,execveat", "-o", str(logfile), "--", *argv]
                       if tracer else argv)
            # Actual single process invocation; includes startup and writing
            # the semantic output. Audit mode adds tracer overhead. No
            # warm-ups, artificial repeated runs or timing thresholds.
            start = time.monotonic_ns()
            proc = subprocess.run(command, cwd=work, capture_output=True, text=True,
                                  timeout=100, preexec_fn=cap_child_stack)
            elapsed_ns = time.monotonic_ns() - start
            assert elapsed_ns > 0
            paths = []
            if tracer:
                trace = logfile.read_text()
                if audit_log:
                    with audit_log.open("a") as retained:
                        retained.write(f"=== {label} ===\n{trace}\n")
                raw = re.findall(r'execve\(("(?:[^"\\]|\\.)*"),', trace)
                paths = [json.loads(call) for call in raw]
                assert paths and all(Path(p).resolve() == cxc for p in paths), (label, trace)
                assert "execveat(" not in trace, (label, trace)
                exec_count += len(paths)
            if error is None:
                assert proc.returncode == 0, (label, proc.returncode, proc.stdout, proc.stderr)
            else:
                assert 0 < proc.returncode < 126 and re.search(error, proc.stderr), (
                    label, proc.returncode, proc.stdout, proc.stderr
                )
                print(f"{label}: observed diagnostic: " + next(
                    line for line in proc.stderr.splitlines() if re.search(error, line)), flush=True)
                assert not (work / output).exists(), (label, output)
            print(f"{label}: compiler_rc={proc.returncode} elapsed_ns={elapsed_ns} "
                  f"exec_audit={len(paths) if tracer else 'not-observed'}", flush=True)
            return proc

        def counters(label, proc, success=False):
            rows = [row for row in proc.stderr.splitlines() if row.startswith("cppgm semantics ")]
            assert len(rows) == 1, (label, proc.stderr)
            fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            keys = ("resolutions", "specializations", "demands", "function_template_requests",
                    "function_template_hits", "function_template_entities", "class_template_requests",
                    "class_template_hits", "class_template_entities", "function_body_requests",
                    "function_body_reuses", "function_body_in_progress", "class_body_requests",
                    "class_body_reuses", "class_body_in_progress", "instantiated_functions",
                    "instantiated_classes", "template_depth_peak")
            values = {key: int(fields[key]) for key in keys}
            print(f"{label} semantic counters: " + " ".join(
                f"{k}={v}" for k, v in values.items()), flush=True)
            if success:
                reports = [row for row in proc.stderr.splitlines() if row.startswith("cppgm stats ")]
                assert len(reports) == 1, (label, proc.stderr)
                phases = dict(re.findall(r"(\w+)=([^\s]+)", reports[0]))
                for key in ("parse_ms", "analyze_ms", "print_ms"):
                    val = float(phases[key])
                    assert math.isfinite(val) and val >= 0, phases
                print(f"{label} producer phases: " + " ".join(
                    f"{k}={phases[k]}" for k in ("parse_ms", "analyze_ms", "print_ms",
                                                "semantic_arena_bytes", "peak_rss_kb")), flush=True)
            return values

        # Primary templates only. The class provides a type name, never
        # object construction or class-value behavior. An unused primary
        # and an incomplete/referenced but undemanded concrete class type
        # must not instantiate a body.
        source = (
            "namespace family {\n"
            "  template<class T> struct Tag { using Type = T; };\n"
            "  template<class T> T relay(T value) { return value; }\n"
            "  template<class T> T unused(T value) { return value; }\n"
            "}\n"
            "using IntAlias = int;\nusing UnsignedAlias = unsigned int;\nusing BoolAlias = bool;\n"
            "using Undemanded = family::Tag<long>;\n"
            "void workload(int i, unsigned int u, bool b) {\n"
        )
        block = ""
        for name, type_name, alias in CASES:
            block += (
                f"  family::relay({name});\n"
                f"  family::relay<{type_name}>({name});\n"
                f"  family::relay<{alias}>({name});\n"
                f"  family::relay<family::Tag<{alias}>::Type>({name});\n"
            )
        source += block * REPEATS + "}\n"
        (work / "reuse.cpp").write_text(source)
        result = run("template-reuse", "reuse.cpp", "reuse.sema")
        values = counters("template-reuse", result, success=True)
        actual = Counter(re.findall(
            r"^[ ]+call-expression prvalue ([^\n]+)\n"
            r"[ ]+callee family::relay function of \(([^\n]+)\) returning ([^\n]+)\n"
            r"[ ]+id-expression lvalue ([^\n]+) ([biu])\n",
            (work / "reuse.sema").read_text(), re.M))
        expected = Counter()
        for name, type_name, _ in CASES:
            expected[(type_name, type_name, type_name, type_name, name)] = 4 * REPEATS
        assert actual == expected, (sum(actual.values()), actual - expected, expected - actual)

        # Canonical arguments converge to just three ordinary function
        # entities despite deduced/explicit/alias/class-member spellings.
        assert values["resolutions"] == CALLS, values
        assert values["function_template_requests"] == CALLS, values
        assert values["function_template_entities"] == len(CASES), values
        assert values["function_template_hits"] == CALLS - len(CASES), values
        # One undemanded Tag<long> type is intentionally formed; only the
        # three class member lookups demand a complete class body.
        assert values["class_template_requests"] == CLASS_QUERIES + 1, values
        assert values["class_template_entities"] == len(CASES) + 1, values
        assert values["class_template_hits"] == CLASS_QUERIES - len(CASES), values
        assert values["instantiated_functions"] == len(CASES), values
        assert values["function_body_requests"] == len(CASES), values
        assert values["function_body_reuses"] == values["function_body_in_progress"] == 0, values
        assert values["instantiated_classes"] == len(CASES), values
        assert values["class_body_requests"] == len(CASES), values
        assert values["class_body_reuses"] == values["class_body_in_progress"] == 0, values
        assert values["template_depth_peak"] >= 1 and values["template_depth_peak"] <= 2, values
        print(f"template-reuse: selected_calls={CALLS} class_alias_queries={CLASS_QUERIES} "
              f"unique_function_bodies={len(CASES)} unique_class_bodies={len(CASES)} "
              "undemanded_class_entities=1", flush=True)

        # A single type parameter cannot deduce to two inconsistent types.
        # These negative sources have no viable target and never execute.
        (work / "mismatch.cpp").write_text(
            "template<class T> T same(T a,T b){return a;}\n"
            "int run(){\n  return same(1,true);\n}\n")
        mismatch = counters("deduction-mismatch", run(
            "deduction-mismatch", "mismatch.cpp", "mismatch.sema",
            error=r"mismatch\.cpp:3:10: no viable function for the call"))
        assert mismatch["function_template_entities"] == mismatch["instantiated_functions"] == 0, mismatch

        (work / "arity.cpp").write_text(
            "template<class T> T relay(T value){return value;}\n"
            "int run(){\n  return relay<int,bool>(1);\n}\n")
        arity = counters("template-arity", run(
            "template-arity", "arity.cpp", "arity.sema",
            error=r"arity\.cpp:3:10: no viable function for the call"))
        assert arity["function_template_entities"] == arity["instantiated_functions"] == 0, arity

        # Intentionally unbounded *compile-time* demand for different
        # primary-template argument types. This is not a runtime recursion
        # test, and is never compiled to an executable. Each new T* is a
        # new canonical key. The explicit internal instantiation depth
        # limit must terminate analysis rather than crash or publish.
        depth_source = "template<class T> int grow() { return grow<T*>(); }"
        depth_column = depth_source.index("{") + 1
        (work / "depth.cpp").write_text(depth_source + "\nint trigger(){return grow<int>();}\n")
        deep = counters("instantiation-depth", run(
            "instantiation-depth", "depth.cpp", "depth.sema",
            error=rf"depth\.cpp:1:{depth_column}: template instantiation nested too deeply"))
        assert deep["template_depth_peak"] == DEPTH_LIMIT + 1, deep
        assert deep["instantiated_functions"] == DEPTH_LIMIT, deep
        assert deep["function_body_requests"] == DEPTH_LIMIT + 1, deep
        assert deep["function_template_entities"] == DEPTH_LIMIT + 1, deep

        print(f"S05_NATIVE_TEMPLATE_INSTANTIATION_TRACE_PASS selected_calls={CALLS} "
              f"class_alias_queries={CLASS_QUERIES} unique_function_bodies=3 "
              f"unique_class_bodies=3 depth_rejected={DEPTH_LIMIT+1} "
              f"child_stack_bytes={STACK_BYTES} semantic_negative_cases=3 "
              f"exec_audit={'passed' if tracer else 'not-observed'} "
              f"observed_cxc_execs={exec_count if tracer else 'n/a'}", flush=True)


if __name__ == "__main__":
    main()
