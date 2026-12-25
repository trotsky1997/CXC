#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S06 Native concept DAG, constraint/cache, partial selection and work-budget trace."""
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

DAG_LEVELS = 24  # existing PA15 normalization DAG pattern
REPEATS = 512
CALLS = REPEATS * 4
CLASS_QUERIES = REPEATS * 4
SHARED_PAIRS = 21
STACK_BYTES = 8 * 1024 * 1024
SUBSUMPTION_WORK_LIMIT = 1 << 22


def cap_child_stack():
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    if hard != resource.RLIM_INFINITY and hard < STACK_BYTES:
        raise RuntimeError("hard stack limit does not admit the test's 8 MiB process")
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
    profile = [str(cxc), "emit", "semantics", "--backend=native", "--compile-device=cpu",
               "--target=linux", "-std=c++23", "-nostdinc", "--stats"]
    exec_count = 0

    with tempfile.TemporaryDirectory(prefix="cxc-s06-constraints-") as tmp:
        work = Path(tmp)

        def run(label, source, output, error=None):
            nonlocal exec_count
            logfile = work / (label + ".exec")
            argv = profile + [source, "-o", output]
            command = ([str(tracer), "-f", "-qq", "-s", "512", "-e",
                        "trace=execve,execveat", "-o", str(logfile), "--", *argv]
                       if tracer else argv)
            started = time.monotonic_ns()
            proc = subprocess.run(command, cwd=work, capture_output=True, text=True,
                                  timeout=100, preexec_fn=cap_child_stack)
            elapsed_ns = time.monotonic_ns() - started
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
            assert elapsed_ns > 0
            print(f"{label}: compiler_rc={proc.returncode} elapsed_ns={elapsed_ns} "
                  f"exec_audit={len(paths) if tracer else 'not-observed'}", flush=True)
            return proc

        def stats(label, proc, positive=False):
            rows = [row for row in proc.stderr.splitlines() if row.startswith("cppgm semantics ")]
            assert len(rows) == 1, (label, proc.stderr)
            fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            keys = ("resolutions", "overload_candidates", "overload_viable",
                    "function_template_entities", "class_template_requests", "class_template_hits",
                    "class_template_entities", "instantiated_classes", "instantiated_functions",
                    "constraint_predicate_requests", "constraint_predicate_hits",
                    "constraint_predicate_evaluations", "constraint_predicate_dependent",
                    "constraint_atomic_checks", "constraint_normalization_requests",
                    "constraint_normalization_hits", "constraint_normalization_builds",
                    "constraint_atom_requests", "constraint_atom_hits",
                    "constraint_subsumption_requests", "constraint_subsumption_hits",
                    "constraint_subsumption_evaluations", "constraint_subsumption_steps",
                    "partial_order_requests", "partial_order_hits", "partial_order_evaluations",
                    "partial_candidates", "partial_matches", "partial_selections")
            values = {k: int(fields[k]) for k in keys}
            assert all(v >= 0 for v in values.values())
            assert values["constraint_predicate_requests"] == (
                values["constraint_predicate_hits"] + values["constraint_predicate_evaluations"])
            assert values["constraint_normalization_requests"] == (
                values["constraint_normalization_hits"] + values["constraint_normalization_builds"])
            assert values["constraint_subsumption_requests"] == (
                values["constraint_subsumption_hits"] + values["constraint_subsumption_evaluations"])
            assert values["partial_order_requests"] == (
                values["partial_order_hits"] + values["partial_order_evaluations"])
            assert values["constraint_atom_hits"] <= values["constraint_atom_requests"]
            print(f"{label} semantic counters: " + " ".join(
                f"{k}={v}" for k, v in values.items()), flush=True)
            if positive:
                reports = [row for row in proc.stderr.splitlines() if row.startswith("cppgm stats ")]
                assert len(reports) == 1, (label, proc.stderr)
                phases = dict(re.findall(r"(\w+)=([^\s]+)", reports[0]))
                for key in ("parse_ms", "analyze_ms", "print_ms"):
                    val = float(phases[key])
                    assert math.isfinite(val) and val >= 0
                print(f"{label} producer phases: " + " ".join(
                    f"{k}={phases[k]}" for k in ("parse_ms", "analyze_ms", "print_ms",
                                                "semantic_arena_bytes", "peak_rss_kb")), flush=True)
            return values

        # Actual historical C0..C24 repeated-edge shape. Logical unfolding
        # would duplicate the atom 2**24 times; a canonical shared DAG and
        # cache must keep actual normalization/evaluation bounded.
        source = "template<class T> concept C0 = sizeof(T)>0;\n"
        for n in range(1, DAG_LEVELS + 1):
            source += f"template<class T> concept C{n} = C{n-1}<T> && C{n-1}<T>;\n"
        source += (
            f"template<class T> concept Wide = C{DAG_LEVELS}<T> && (sizeof(T)>1);\n"
            f"template<class T> requires C{DAG_LEVELS}<T> int select(T){{return 17;}}\n"
            "template<class T> requires Wide<T> unsigned int select(T){return 42u;}\n"
            "using IntAlias=int;\nusing BoolAlias=bool;\n"
            "void work(int i,bool b){\n"
        )
        source += ("  select(i);\n  select<IntAlias>(i);\n  select(b);\n  select<BoolAlias>(b);\n" * REPEATS)
        source += "}\n"
        (work / "dag.cpp").write_text(source)
        dag = stats("constraint-dag", run("constraint-dag", "dag.cpp", "dag.sema"), positive=True)
        text = (work / "dag.sema").read_text()
        actual = Counter(re.findall(
            r"^[ ]+call-expression prvalue ([^\n]+)\n"
            r"[ ]+callee select function of \(([^\n]+)\) returning ([^\n]+)\n"
            r"[ ]+id-expression lvalue ([^\n]+) ([ib])\n", text, re.M))
        expected = Counter({("unsigned int", "int", "unsigned int", "int", "i"): 2 * REPEATS,
                            ("int", "bool", "int", "bool", "b"): 2 * REPEATS})
        assert actual == expected, (sum(actual.values()), actual - expected, expected - actual)
        assert dag["resolutions"] == CALLS and dag["overload_candidates"] == 2 * CALLS, dag
        # Int: both candidates satisfy constraints and the refined one wins.
        # Bool: the refined one is disqualified before conversion ranking.
        assert dag["overload_viable"] == 6 * REPEATS, dag
        # Two concrete types, 25 concept predicates + refinement and two
        # constrained function heads: bounded actual evaluations, with
        # repeated calls and repeated concept edges reusing decisions.
        assert 0 < dag["constraint_predicate_evaluations"] <= 64, dag
        assert dag["constraint_predicate_hits"] >= 2 * CALLS - 128, dag
        assert dag["constraint_predicate_requests"] <= 8 * CALLS + 16 * (DAG_LEVELS + 1), dag
        assert 0 < dag["constraint_atomic_checks"] <= 8 * (DAG_LEVELS + 1) + 64, dag
        assert 0 < dag["constraint_normalization_builds"] <= DAG_LEVELS + 8, dag
        assert dag["constraint_normalization_hits"] > 0, dag
        assert dag["constraint_normalization_requests"] <= 4 * (DAG_LEVELS + 1) + 32, dag
        assert 0 < dag["constraint_atom_requests"] <= 8, dag
        assert 0 < dag["constraint_subsumption_evaluations"] <= 8, dag
        assert dag["constraint_subsumption_hits"] > 0, dag
        assert dag["constraint_subsumption_steps"] <= 4096, dag
        print(f"constraint-dag: selected_calls={CALLS} levels={DAG_LEVELS} "
              f"int_more_constrained={2*REPEATS} bool_base={2*REPEATS}", flush=True)

        # Actual primary / pointer partial / more-specialized const pointer
        # partial / explicit specialization type-only selection; never
        # form class values or use pointers as runtime values.
        source = (
            "template<class T> struct Form { using Type=int; };\n"
            "template<class T> struct Form<T*> { using Type=unsigned int; };\n"
            "template<class T> struct Form<const T*> { using Type=bool; };\n"
            "template<> struct Form<bool> { using Type=long; };\n"
            "using Plain=int;\nusing Ptr=int*;\nusing ConstPtr=const int*;\nusing Explicit=bool;\n"
        )
        aliases = (("plain", "Plain", "int"), ("pointer", "Ptr", "unsigned int"),
                   ("qualified", "ConstPtr", "bool"), ("direct", "Explicit", "long int"))
        expected_aliases = Counter()
        for n in range(REPEATS):
            for prefix, synonym, type_name in aliases:
                name = f"{prefix}{n}"
                source += f"using {name}=Form<{synonym}>::Type;\n"
                expected_aliases[(name, type_name)] = 1
        (work / "specialize.cpp").write_text(source)
        partial = stats("partial-selection", run(
            "partial-selection", "specialize.cpp", "specialize.sema"), positive=True)
        actual_aliases = Counter(re.findall(
            r"^[ ]+type-alias ((?:plain|pointer|qualified|direct)\d+) (.+)$",
            (work / "specialize.sema").read_text(), re.M))
        assert actual_aliases == expected_aliases, (sum(actual_aliases.values()), actual_aliases - expected_aliases,
                                                    expected_aliases - actual_aliases)
        assert partial["class_template_hits"] >= CLASS_QUERIES - 8, partial
        assert partial["class_template_entities"] <= 8, partial
        assert partial["instantiated_classes"] == 3, partial
        assert 0 < partial["partial_candidates"] <= 12, partial
        assert partial["partial_matches"] == 3 and partial["partial_selections"] == 2, partial
        assert 0 < partial["partial_order_evaluations"] <= 8, partial
        print(f"partial-selection: typed_alias_queries={CLASS_QUERIES} "
              "primary+pointer+const_pointer+explicit=4 cases", flush=True)

        # A false left operand must not substitute its right type
        # requirement. Neither failing constrained call publishes semantics.
        (work / "short.cpp").write_text(
            "template<class T> concept Guard = false && requires { typename T::missing; };\n"
            "template<class T> requires Guard<T> int reject(T){return 1;}\n"
            "int invoke(){\n  return reject(1);\n}\n")
        short = stats("short-circuit", run(
            "short-circuit", "short.cpp", "short.sema",
            error=r"short\.cpp:4:10: no viable function for the call"))
        assert short["overload_viable"] == short["function_template_entities"] == 0, short
        assert 0 < short["constraint_atomic_checks"] <= 2, short
        (work / "missing.cpp").write_text(
            "template<class T> concept Has = requires { typename T::missing; };\n"
            "template<class T> requires Has<T> int reject(T){return 1;}\n"
            "int invoke(){\n  return reject(1);\n}\n")
        missing = stats("missing-requirement", run(
            "missing-requirement", "missing.cpp", "missing.sema",
            error=r"missing\.cpp:4:10: no viable function for the call"))
        assert missing["overload_viable"] == missing["function_template_entities"] == 0, missing

        # Equal truth is not identical atomic origin. Distinct declarations
        # do not subsume one another just because both evaluate true.
        (work / "ambiguous.cpp").write_text(
            "template<class T> concept A = sizeof(T)>0;\n"
            "template<class T> concept B = sizeof(T)>0;\n"
            "template<class T> requires A<T> int pick(T);\n"
            "template<class T> requires B<T> unsigned int pick(T);\n"
            "int invoke(){\n  return pick(1);\n}\n")
        ambiguous = stats("atomic-ambiguity", run(
            "atomic-ambiguity", "ambiguous.cpp", "ambiguous.sema",
            error=r"ambiguous\.cpp:6:10: ambiguous call to overloaded function"))
        assert ambiguous["overload_viable"] == 2 and ambiguous["instantiated_functions"] == 0, ambiguous
        assert ambiguous["constraint_subsumption_evaluations"] > 0, ambiguous

        (work / "partial-bad.cpp").write_text(
            "template<class T,class U> struct Both{using Type=int;};\n"
            "template<class T,class U> struct Both<T*,U>{using Type=bool;};\n"
            "template<class T,class U> struct Both<T,U*>{using Type=unsigned int;};\n"
            "using Bad=Both<int*,int*>::Type;\n")
        bad = stats("partial-ambiguity", run(
            "partial-ambiguity", "partial-bad.cpp", "partial-bad.sema",
            error=r"partial-bad\.cpp:4:11: a specialization matches several partial specializations, none more specialized"))
        assert bad["partial_matches"] == 2 and bad["partial_selections"] == 0, bad
        assert bad["partial_order_evaluations"] > 0, bad

        # Both formulas are true of int and have the same 42 shared atomic
        # identities, but their reversed conjunctions are not the same
        # structural DAG root/subtree. Their exponential DNF alternative
        # traversal must hit the actual producer work limit, not hang or
        # silently claim a winner. No failing source is executed.
        source = ""
        for n in range(SHARED_PAIRS):
            source += f"template<class T> concept A{n}=sizeof(T)>0;\n"
            source += f"template<class T> concept B{n}=sizeof(T)>0;\n"
        forward = " && ".join(f"(A{n}<T> || B{n}<T>)" for n in range(SHARED_PAIRS))
        reverse = " && ".join(f"(A{n}<T> || B{n}<T>)" for n in reversed(range(SHARED_PAIRS)))
        source += (
            f"template<class T> concept Forward = {forward};\n"
            f"template<class T> concept Reverse = {reverse};\n"
            "template<class T> requires Forward<T> int heavy(T);\n"
            "template<class T> requires Reverse<T> unsigned int heavy(T);\n"
            "int invoke(){\n  return heavy(1);\n}\n"
        )
        (work / "budget.cpp").write_text(source)
        limit = stats("subsumption-resource-limit", run(
            "subsumption-resource-limit", "budget.cpp", "budget.sema",
            error=r"constraint subsumption work (?:budget|limit) exceeded"))
        assert limit["constraint_subsumption_evaluations"] > 0, limit
        # The budget is per ordered pair; real aggregate steps also include
        # any earlier pairs resolved in this invocation.
        assert SUBSUMPTION_WORK_LIMIT <= limit["constraint_subsumption_steps"] <= (
            SUBSUMPTION_WORK_LIMIT * limit["constraint_subsumption_evaluations"]), limit
        assert limit["instantiated_functions"] == 0, limit

        print(f"S06_NATIVE_CONSTRAINTS_TRACE_PASS selected_calls={CALLS} "
              f"dag_levels={DAG_LEVELS} class_alias_queries={CLASS_QUERIES} "
              f"rejected_shared_pairs={SHARED_PAIRS} child_stack_bytes={STACK_BYTES} "
              f"semantic_negative_cases=5 exec_audit={'passed' if tracer else 'not-observed'} "
              f"observed_cxc_execs={exec_count if tracer else 'n/a'}", flush=True)


if __name__ == "__main__":
    main()
