#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S04 Native non-template scalar conversion and overload work."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import resource
import subprocess
import tempfile

REPEATS = 128
STACK_BYTES = 2 * 1024 * 1024
TARGET_TYPES = ("bool", "int", "unsigned int", "long", "unsigned long",
                "long long", "unsigned long long", "double")
# Each argument remains the same type in both positions. The homogeneous
# candidate with the best exact/promotion sequences must dominate every
# deliberately added mixed pair.
CASES = (
    ("b", "bool", "bool"),
    ("s", "short int", "int"),
    ("i", "int", "int"),
    ("u", "unsigned int", "unsigned int"),
    ("l", "long int", "long int"),
    ("ul", "unsigned long int", "unsigned long int"),
    ("ll", "long long int", "long long int"),
    ("ull", "unsigned long long int", "unsigned long long int"),
    ("f", "float", "double"),
    ("d", "double", "double"),
)
CALLS = REPEATS * len(CASES)
VIABLE = 32
VISITED = VIABLE + 2


def cap_child_stack():
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    if hard != resource.RLIM_INFINITY and hard < STACK_BYTES:
        raise RuntimeError("hard stack limit does not admit 2 MiB")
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
    native = [str(cxc), "--backend=native", "--compile-device=cpu",
              "--target=linux", "-std=c++23", "-nostdinc"]
    semantic = [str(cxc), "emit", "semantics", *native[1:], "--stats"]
    exec_count = 0

    with tempfile.TemporaryDirectory(prefix="cxc-s04-overload-") as tmp:
        work = Path(tmp)

        def run(label, argv, error=None):
            nonlocal exec_count
            logfile = work / (label + ".exec")
            command = ([str(tracer), "-f", "-qq", "-s", "512", "-e",
                        "trace=execve,execveat", "-o", str(logfile), "--", *argv]
                       if tracer else argv)
            proc = subprocess.run(command, cwd=work, capture_output=True, text=True,
                                  timeout=75, preexec_fn=cap_child_stack)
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
                    row for row in proc.stderr.splitlines() if re.search(error, row)), flush=True)
            print(f"{label}: compiler_rc={proc.returncode}, exec_audit="
                  f"{len(paths) if tracer else 'not-observed'}", flush=True)
            return proc

        def counters(label, proc):
            rows = [row for row in proc.stderr.splitlines() if row.startswith("cppgm semantics ")]
            assert len(rows) == 1, (label, proc.stderr)
            fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            keys = ("expressions", "conversions", "resolutions", "candidates",
                    "overload_candidates", "overload_viable", "conversion_sequences",
                    "overload_comparisons", "conversion_rank_comparisons",
                    "conversion_intern_requests", "conversion_intern_hits",
                    "conversion_intern_probes", "conversion_intern_records",
                    "conversion_rehash_probes")
            values = {key: int(fields[key]) for key in keys}
            requests = values["conversion_intern_requests"]
            assert requests == values["conversion_intern_hits"] + values["conversion_intern_records"]
            assert requests <= values["conversion_intern_probes"] <= 8 * requests + 64
            print(f"{label} semantic counters: " + " ".join(
                f"{k}={v}" for k, v in values.items()), flush=True)
            return values

        # One finite overload set: eight homogeneous pairs, all twenty-four
        # unique mixed pairs at three distinct cyclic offsets, and two
        # incorrect arities. No template, member call, class conversion,
        # pointer or runtime arithmetic here.
        source = "".join(f"void choose({t}, {t});\n" for t in TARGET_TYPES)
        for step in (1, 2, 3):
            source += "".join(
                f"void choose({t}, {TARGET_TYPES[(i+step)%len(TARGET_TYPES)]});\n"
                for i, t in enumerate(TARGET_TYPES))
        source += "void choose(int);\nvoid choose(int,int,int);\n"
        source += ("void workload(bool b, short s, int i, unsigned int u, long l, "
                   "unsigned long ul, long long ll, unsigned long long ull, float f, double d) {\n")
        block = "".join(f"  choose({name},{name});\n" for name, _, _ in CASES)
        source += block * REPEATS + "}\n"
        (work / "ranking.cpp").write_text(source)
        proc = run("ranking-matrix", semantic + ["ranking.cpp", "-o", "ranking.sema"])
        values = counters("ranking-matrix", proc)
        text = (work / "ranking.sema").read_text()
        rows = re.findall(
            r"^[ ]+call-expression prvalue void\n"
            r"[ ]+callee choose function of \(([^\n]+)\) returning void\n"
            r"[ ]+id-expression lvalue ([^\n]+) ([a-z]+)\n"
            r"[ ]+id-expression lvalue ([^\n]+) ([a-z]+)\n", text, re.M
        )
        observed = Counter(rows)
        expected = Counter()
        for name, source_type, target_type in CASES:
            expected[(f"{target_type}, {target_type}", source_type, name, source_type, name)] = REPEATS
        assert observed == expected, (len(rows), observed - expected, expected - observed)
        # Each call is resolved once. Every viable scalar pair needs exactly
        # two argument classification attempts. Wrong arities cannot reach
        # classification. The two-pass best/confirmation algorithm needs at
        # most 2*(N-1) candidate comparisons, each comparing two arguments.
        assert values["resolutions"] == CALLS, values
        assert values["candidates"] == values["overload_candidates"] == CALLS * VISITED, values
        assert values["overload_viable"] == CALLS * VIABLE, values
        assert values["conversion_sequences"] == CALLS * VIABLE * 2, values
        assert 0 < values["overload_comparisons"] <= 2 * (VIABLE - 1) * CALLS, values
        assert 0 < values["conversion_rank_comparisons"] <= 2 * values["overload_comparisons"], values
        assert 0 < values["conversions"] <= 4 * CALLS, values
        # The selected standard conversions belong to a fixed finite set
        # of ten source/target pairs, despite thousands of applications.
        assert 0 < values["conversion_intern_records"] <= 32, values
        assert values["conversion_intern_hits"] >= 2 * CALLS - 32, values
        assert values["conversion_intern_requests"] <= 4 * CALLS, values
        assert values["conversion_rehash_probes"] == 0, values
        print(f"ranking: selected_calls={CALLS} short_promotions={REPEATS} "
              f"float_promotions={REPEATS} wrong_arity_pruned={2*CALLS}", flush=True)

        # One better conversion per candidate, no globally dominating winner.
        # Legal scalar declarations; the call itself is ill-formed.
        (work / "ambiguous.cpp").write_text(
            "void choose(int,long);\nvoid choose(long,int);\n"
            "void invoke(int a,int b) {\n  choose(a,b);\n}\n")
        ambiguous = run("ambiguous-ranking", semantic + ["ambiguous.cpp", "-o", "ambiguous.sema"],
                        error=r"ambiguous\.cpp:4:3: ambiguous call to overloaded function")
        bad_ranks = counters("ambiguous-ranking", ambiguous)
        assert bad_ranks["resolutions"] == 1
        assert bad_ranks["overload_candidates"] == bad_ranks["overload_viable"] == 2
        assert bad_ranks["conversion_sequences"] == 4
        assert 0 < bad_ranks["overload_comparisons"] <= 2
        assert 0 < bad_ranks["conversion_rank_comparisons"] <= 4
        assert bad_ranks["conversion_intern_records"] == 0
        assert not (work / "ambiguous.sema").exists()

        # Neither non-const lvalue reference can bind these prvalue
        # arguments: no viable function. Reject before publishing facts.
        (work / "nonviable.cpp").write_text(
            "void bind(int&,int&);\nvoid bind(long&,long&);\n"
            "void invoke() {\n  bind(1,1);\n}\n")
        rejected = run("nonviable-conversion", semantic + ["nonviable.cpp", "-o", "nonviable.sema"],
                       error=r"nonviable\.cpp:4:3: no viable function for the call")
        nonviable = counters("nonviable-conversion", rejected)
        assert nonviable["resolutions"] == 1 and nonviable["overload_candidates"] == 2
        assert nonviable["overload_viable"] == 0 and nonviable["conversion_sequences"] == 2
        assert nonviable["overload_comparisons"] == nonviable["conversion_rank_comparisons"] == 0
        assert nonviable["conversion_intern_records"] == 0
        assert not (work / "nonviable.sema").exists()

        # The procedural semantics workload above is not automatically
        # Strict-admissible. This separate concrete two-arg call is:
        # (int,bool) wins by bool promotion and exact match over
        # (unsigned,int)'s conversion and promotion. Run only its proved
        # scalar result with the actual internal Native linker.
        (work / "checked.cpp").write_text(
            "int choose(int a,bool b){return 42;}\n"
            "int choose(unsigned a,int b){return 17;}\n"
            "int main(){bool a=true;bool b=false;return choose(a,b);}\n")
        run("strict-selected-call", native + ["--strict", "-c", "checked.cpp", "-o", "checked.o"])
        obj = (work / "checked.o").read_bytes()
        assert obj.startswith(b"\x7fELF\x02\x01") and obj[16:18] == b"\x01\x00"
        run("strict-internal-link", native + ["--linker=cxclinker", "checked.o", "-o", "checked"])
        selected = subprocess.run([str(work / "checked")], cwd=work, capture_output=True, timeout=10)
        assert (selected.returncode, selected.stdout, selected.stderr) == (42, b"", b""), selected
        print("strict-selected-call: actual internal-link executable return=42", flush=True)
        print(f"S04_NATIVE_CONVERSION_OVERLOAD_TRACE_PASS selected_calls={CALLS} "
              f"viable_per_call={VIABLE} candidate_set={VISITED} "
              f"child_stack_bytes={STACK_BYTES} semantic_negative_locations=2 "
              f"exec_audit={'passed' if tracer else 'not-observed'} "
              f"observed_cxc_execs={exec_count if tracer else 'n/a'}", flush=True)


if __name__ == "__main__":
    main()
