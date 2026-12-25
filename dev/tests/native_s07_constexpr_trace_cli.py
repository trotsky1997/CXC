#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S07 Native integral constant evaluation, memo correctness, and budget trace."""
import argparse
import json
import math
from pathlib import Path
import re
import resource
import subprocess
import tempfile
import time

STACK_BYTES = 8 * 1024 * 1024
CALLS = 1024
MEMO_LIMIT = 4096

def cap_child_stack():
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    if hard != resource.RLIM_INFINITY and hard < STACK_BYTES:
        raise RuntimeError("hard stack limit below 8 MiB")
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
    with tempfile.TemporaryDirectory(prefix="cxc-s07-constexpr-") as tmp:
        work = Path(tmp)

        def run(label, source, error=None, extra=(), preserve=False):
            nonlocal exec_count
            src = work / (label + ".cpp")
            dst = src.with_suffix(".sema")
            src.write_text(source)
            marker = b"previous semantic output\n"
            if preserve:
                dst.write_bytes(marker)
            logfile = work / (label + ".exec")
            argv = profile + list(extra) + [src.name, "-o", dst.name]
            cmd = ([str(tracer), "-f", "-qq", "-s", "512", "-e", "trace=execve,execveat",
                    "-o", str(logfile), "--", *argv] if tracer else argv)
            t0 = time.monotonic_ns()
            proc = subprocess.run(cmd, cwd=work, capture_output=True, text=True,
                                  timeout=100, preexec_fn=cap_child_stack)
            elapsed = time.monotonic_ns() - t0
            paths = []
            if tracer:
                trace = logfile.read_text()
                if audit_log:
                    with audit_log.open("a") as retained:
                        retained.write(f"=== {label} ===\n{trace}\n")
                paths = [json.loads(p) for p in re.findall(r'execve\(("(?:(?:[^"\\])|\\.)*"),', trace)]
                assert paths and all(Path(p).resolve() == cxc for p in paths), (label, trace)
                assert "execveat(" not in trace, (label, trace)
                exec_count += len(paths)
            if error:
                assert 0 < proc.returncode < 126 and re.search(error, proc.stderr), (label, proc.returncode, proc.stderr)
                assert dst.read_bytes() == marker if preserve else not dst.exists(), label
                print(f"{label}: observed diagnostic: " + next(
                    line for line in proc.stderr.splitlines() if re.search(error,line)), flush=True)
            else:
                assert proc.returncode == 0 and dst.stat().st_size > 0, (label, proc.returncode, proc.stderr)
            assert elapsed > 0
            print(f"{label}: compiler_rc={proc.returncode} elapsed_ns={elapsed} "
                  f"exec_audit={len(paths) if tracer else 'not-observed'}", flush=True)
            rows = [r for r in proc.stderr.splitlines() if r.startswith("cppgm semantics ")]
            assert len(rows) == 1, (label, proc.stderr)
            fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            keys = COUNTER_KEYS
            stats = {k: int(fields[k]) for k in keys}
            assert all(v >= 0 for v in stats.values()), stats
            assert stats["constant_steps"] == stats["constant_steps_executed"] + stats["constant_steps_reused"], stats
            assert stats["constant_memo_requests"] == stats["constant_memo_hits"] + stats["constant_memo_misses"], stats
            assert stats["constant_call_reuses"] <= stats["constant_memo_hits"], stats
            assert stats["constant_call_body_executions"] + stats["constant_call_reuses"] <= stats["constant_call_body_requests"], stats
            assert stats["constant_call_depth_peak"] <= 512, stats
            print(f"{label} evaluator counters: " + " ".join(f"{k}={v}" for k,v in stats.items()), flush=True)
            if not error:
                reports = [r for r in proc.stderr.splitlines() if r.startswith("cppgm stats ")]
                assert len(reports) == 1, (label, proc.stderr)
                phases = dict(re.findall(r"(\w+)=([^\s]+)", reports[0]))
                for key in ("parse_ms","analyze_ms","print_ms"):
                    val = float(phases[key])
                    assert math.isfinite(val) and val >= 0
                print(f"{label} producer phases: " + " ".join(f"{k}={phases[k]}" for k in
                    ("parse_ms","analyze_ms","print_ms","semantic_arena_bytes","peak_rss_kb")), flush=True)
            return stats, dst.read_text() if not error else ""

        # One evaluation of a scalar loop. Four distinct converted int keys;
        # cache storage must stay proportional to distinct keys, not calls.
        source = """constexpr int score(int n){ return n*3+1; }
constexpr int work(){
  int total=0;
  for(int i=0;i<1024;++i) total+=score(i%4);
  return total;
}
constexpr int result=work();
static_assert(result==5632);
using ValueType=decltype(work());
"""
        repeated, dump = run("repeat", source)
        assert re.search(r"^\s+type-alias ValueType int$", dump, re.M), dump
        assert repeated["constant_call_builds"] <= 8 and repeated["constant_call_reuses"] >= CALLS-8, repeated
        assert repeated["constant_steps"] > CALLS and repeated["constant_steps_reused"] > CALLS, repeated
        assert repeated["constant_call_body_executions"] <= 16, repeated
        assert repeated["constant_memo_hits"] >= CALLS-8 and repeated["constant_memo_misses"] <= 8, repeated

        # Historical PA evaluator memo case: overlapping recursive calls;
        # change keys and reference state in one evaluation. A cache hit
        # must not skip argument side effects or alias distinct values.
        source = """constexpr int fib(int n){return n<2?n:fib(n-1)+fib(n-2);}
constexpr int n=fib(22);
static_assert(n==17711);
constexpr int score(int n){return n+10;}
constexpr int bump(int& n){return ++n;}
constexpr int effects(){
  int n=0;
  int a=score((++n,1));
  int b=score((++n,1));
  int c=bump(n);
  int d=bump(n);
  return a+b+n+c+d;
}
static_assert(effects()==33);
consteval unsigned immediate(unsigned x){return x+1u;}
constexpr unsigned x=immediate(41u);
static_assert(x==42u);
constexpr bool y=immediate(0u)==1u;
static_assert(y);
using UnsignedType=decltype(immediate(0u));
"""
        memo, dump = run("memo", source)
        assert re.search(r"^\s+type-alias UnsignedType unsigned int$", dump, re.M), dump
        assert 23 <= memo["constant_call_builds"] < 100 and memo["constant_call_reuses"] > 10, memo
        assert memo["constant_steps_reused"] > 10 * memo["constant_steps_executed"], memo

        # Actual 4096-entry cache cap; a larger distinct-key tree must
        # complete correctly without silently skipping uncached branches.
        saturation, _ = run("saturation",
            "constexpr int tree(int n){return n>3000?n:tree(n*2)+tree(n*2+1);}\n"
            "static_assert(tree(1)==13507501);\n")
        assert saturation["constant_call_builds"] == MEMO_LIMIT and saturation["constant_memo_saturated"] > 0, saturation

        # Cached result is a logical-budget charge, not permission to evade
        # nested depth or step limits. Compile-only negatives, no execution.
        depth, _ = run("depth",
            "constexpr int descend(int n){return n?descend(n-1)+1:0;}\n"
            "constexpr int outer(int n){return n?outer(n-1)+1:descend(500);}\n"
            "constexpr int value=(descend(500),outer(32));\n",
            r"depth\.cpp:[123]:\d+:.*constexpr calls nested too deeply", preserve=True)
        assert depth["constant_call_builds"] >= 500 and depth["constant_depth_rejections"] > 0, depth
        steps, _ = run("steps",
            "constexpr int fib(int n){return n<2?n:fib(n-1)+fib(n-2);}\n"
            "constexpr int value=fib(22);\n",
            r"steps\.cpp:[12]:\d+:.*constant evaluation exceeds its step budget",
            extra=("-fconstexpr-ops-limit=100000",))
        assert steps["constant_call_reuses"] > 0 and steps["constant_step_rejections"] > 0, steps
        run("invalid-arg",
            "constexpr int inverse(int n){return 12/n;}\n"
            "constexpr int value=inverse(3)+inverse(0);\n",
            r"invalid-arg\.cpp:[12]:\d+:.*an arithmetic operation with an undefined result")
        run("runtime-immediate",
            "consteval int immediate(int n){return n;}\n"
            "int invalid(int n){return immediate(n);}\n",
            r"runtime-immediate\.cpp:2:\d+:.*(?:constant|immediate|lifetime)")
        print(f"S07_NATIVE_CONSTEXPR_TRACE_PASS repeated_calls={CALLS} distinct_keys=4 "
              f"memo_limit={MEMO_LIMIT} negative_transactions=4 "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_cxc_execs={exec_count}", flush=True)

COUNTER_KEYS = ("constant_evaluations", "constant_interpreter_runs", "constant_steps",
                "constant_steps_executed", "constant_steps_reused", "constant_call_builds",
                "constant_call_reuses", "constant_call_body_requests", "constant_call_body_executions",
                "constant_memo_requests", "constant_memo_hits", "constant_memo_misses",
                "constant_memo_saturated", "constant_call_depth_peak", "constant_step_rejections",
                "constant_depth_rejections", "constant_call_proof_sites", "constant_call_proof_observations")

if __name__ == "__main__":
    main()

