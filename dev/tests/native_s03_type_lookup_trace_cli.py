#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S03 PA6 Native canonical type and bounded namespace lookup work."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import resource
import subprocess
import tempfile

GROUPS = 512
DEPTH = 256
STACK_BYTES = 2 * 1024 * 1024


def cap_child_stack():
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
    profile = [str(cxc), "emit", "types", "--backend=native", "--compile-device=cpu",
               "--target=linux", "-std=c++23", "-nostdinc", "--stats"]
    exec_count = 0

    with tempfile.TemporaryDirectory(prefix="cxc-s03-type-lookup-") as tmp:
        work = Path(tmp)

        def run(label, source, output, error=None):
            nonlocal exec_count
            logfile = work / (label + ".exec")
            argv = profile + [source, "-o", output]
            command = ([str(tracer), "-f", "-qq", "-s", "512", "-e",
                        "trace=execve,execveat", "-o", str(logfile), "--", *argv]
                       if tracer else argv)
            proc = subprocess.run(command, cwd=work, capture_output=True, text=True,
                                  preexec_fn=cap_child_stack, timeout=75)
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
            fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            counters = {key: int(fields[key]) for key in (
                "tokens", "scopes", "bindings", "entities", "types", "names",
                "lookups", "member_cache", "semantic_arena_bytes",
                "type_intern_requests", "type_intern_hits", "type_intern_probes",
                "name_find_calls", "name_find_fast_misses", "name_find_probes",
                "namespace_visits")}
            # Production counters observe calls, reuses, actual table probes,
            # and newly visited namespace scopes in the real search.
            assert counters["types"] > 0 and counters["lookups"] > 0
            assert counters["semantic_arena_bytes"] > 0
            requests = counters["type_intern_requests"]
            hits = counters["type_intern_hits"]
            probes = counters["type_intern_probes"]
            calls = counters["name_find_calls"]
            misses = counters["name_find_fast_misses"]
            name_probes = counters["name_find_probes"]
            assert requests == hits + counters["types"]
            assert requests <= probes <= 8 * requests + 64
            assert 0 <= misses <= calls
            # The declaration table's fast miss avoids probing; all other
            # searches inspect at least one slot. These fixed low-load
            # workloads permit a conservative average probe allowance.
            assert calls - misses <= name_probes <= 12 * (calls - misses) + 64
            print(f"{label} semantic counters: " + " ".join(
                f"{k}={v}" for k, v in counters.items()), flush=True)
            return counters

        # A fixed type set through namespace + class aliases. These are
        # declaration/type-formation operations only; no class objects,
        # pointer dereference, reference binding expression or conversions.
        source = (
            "namespace source_types {\n"
            "  struct Holder { using Pointer = const int*; };\n"
            "  using HolderAlias = Holder;\n"
            "  using Ref = int&;\n"
            "  using Collapsed = Ref&&;\n"
            "  using Array = int[3];\n"
            "}\n"
            "namespace view = source_types;\n"
        )
        for i in range(GROUPS):
            source += (
                f"extern view::HolderAlias::Pointer p{i};\n"
                f"extern const int* p{i};\n"
                f"extern view::Collapsed r{i};\n"
                f"extern int& r{i};\n"
                f"extern const view::Array a{i};\n"
                f"extern const int a{i}[3];\n"
            )
        source += "extern char plain_char;\nextern signed char signed_byte;\n"
        (work / "canonical.cpp").write_text(source)
        proc = run("canonical-types", "canonical.cpp", "canonical.types")
        counts = stats("canonical-types", proc)
        actual = Counter((name, type_name) for name, type_name in re.findall(
            r"^\s*variable ([pra]\d+) (.+)$", (work / "canonical.types").read_text(), re.M))
        wanted = Counter()
        for i in range(GROUPS):
            wanted[(f"p{i}", "pointer to const int")] = 2
            wanted[(f"r{i}", "lvalue-reference to int")] = 2
            wanted[(f"a{i}", "array of 3 const int")] = 2
        assert actual == wanted, (len(actual), len(wanted), actual - wanted, wanted - actual)
        canonical_text = (work / "canonical.types").read_text()
        assert "variable plain_char char" in canonical_text
        assert "variable signed_byte signed char" in canonical_text
        # Thousands of equivalent type formations must not build one type
        # per spelling. This workload has only a handful of derived types
        # plus the Native fundamental pool. A 128-entry cap accommodates
        # that finite set and rejects unbounded per-query duplication.
        assert counts["types"] <= 128, counts
        assert counts["lookups"] <= 32 * GROUPS + 512, counts
        assert counts["member_cache"] <= 32, counts
        # Direct declarator forms repeatedly intern the same structures;
        # at most three could be the first formation instead of a hit.
        assert counts["type_intern_hits"] >= 3 * GROUPS - 3, counts
        assert counts["name_find_calls"] <= 64 * GROUPS + 4096, counts
        assert counts["namespace_visits"] <= 16 * GROUPS + 256, counts
        print(f"canonical: compatible_declaration_pairs={3*GROUPS} distinct_names={3*GROUPS}", flush=True)

        # A real 256-namespace transitive using graph. Reopen its first
        # namespace after the initial lookup to introduce the last-to-first
        # cycle; existing lookup identities must not be overwritten, and
        # a later direct declaration shadows the imported type.
        graph = "namespace N0 { using Leaf = int; }\n"
        for i in range(1, DEPTH):
            graph += f"namespace N{i} {{ using namespace N{i-1}; }}\n"
        graph += (
            f"namespace sink {{ using namespace N{DEPTH-1}; Leaf before_cycle; }}\n"
            f"namespace N0 {{ using namespace N{DEPTH-1}; }}\n"
            "namespace sink { Leaf after_cycle; using Leaf = char; Leaf after_shadow; }\n"
        )
        (work / "graph.cpp").write_text(graph)
        result = run("cyclic-lookup", "graph.cpp", "graph.types")
        deep = stats("cyclic-lookup", result)
        text = (work / "graph.types").read_text()
        for declaration in ("variable before_cycle int", "variable after_cycle int",
                            "variable after_shadow char"):
            assert text.count(declaration) == 1, declaration
        # There is one finite graph of 256 namespaces and a small fixed
        # number of queries. Both positive traversals must actually visit
        # the namespace chain; cycle/dedup must not repeat it unboundedly.
        assert deep["scopes"] >= DEPTH, deep
        assert deep["types"] <= 128, deep
        assert deep["lookups"] <= 12 * DEPTH + 256, deep
        assert deep["name_find_calls"] <= 24 * DEPTH + 1024, deep
        assert 2 * DEPTH <= deep["namespace_visits"] <= 8 * DEPTH + 512, deep

        # Semantic unknown-name diagnostics through the same cyclic graph:
        # no parser-style fallback name may be accepted as a type.
        suffix = f"namespace missing {{ using namespace N{DEPTH-1};\n  MissingType unknown;\n}}\n"
        unknown_line = len(graph.splitlines()) + 2
        (work / "unknown.cpp").write_text(graph + suffix)
        run("deep-unknown", "unknown.cpp", "unknown.types",
            error=rf"unknown\.cpp:{unknown_line}:3: undeclared name")
        assert not (work / "unknown.types").exists()

        # Distinct one-byte types remain distinct; same spelling of an
        # ordinary variable cannot be redeclared as a different type.
        mismatch = "extern char same_name;\nextern signed char same_name;\n"
        mismatch_column = mismatch.splitlines()[1].index("same_name") + 1
        (work / "mismatch.cpp").write_text(mismatch)
        run("distinct-type-conflict", "mismatch.cpp", "mismatch.types",
            error=rf"mismatch\.cpp:2:{mismatch_column}: conflicting declaration of a variable")
        assert not (work / "mismatch.types").exists()

        print(f"S03_NATIVE_TYPE_LOOKUP_TRACE_PASS alias_pairs={3*GROUPS} "
              f"namespace_depth={DEPTH} child_stack_bytes={STACK_BYTES} "
              f"semantic_negative_locations=2 exec_audit={'passed' if tracer else 'not-observed'} "
              f"observed_cxc_execs={exec_count if tracer else 'n/a'}", flush=True)


if __name__ == "__main__":
    main()
