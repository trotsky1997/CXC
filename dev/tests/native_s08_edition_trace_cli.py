#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S08 Native edition-specific semantic work, counted named target lookup, and rejection."""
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

STACK_BYTES = 8 * 1024 * 1024
DEPTH = 64
PAIRS = 512
CAST_REPEATS = 256
DELETED_CALLS = 512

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
               "--target=linux", "-nostdinc", "--stats"]
    exec_count = 0
    with tempfile.TemporaryDirectory(prefix="cxc-s08-editions-") as tmp:
        work = Path(tmp)

        def run(label, edition, source, error=None, preserve=False, semantic_failure=True):
            nonlocal exec_count
            src = work / (label + ".cpp")
            dst = src.with_suffix(".sema")
            src.write_text(source)
            marker = b"previous semantic output\n"
            if preserve:
                dst.write_bytes(marker)
            logfile = work / (label + ".exec")
            argv = profile + [f"-std=c++{edition}", src.name, "-o", dst.name]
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
            print(f"{label}: edition=c++{edition} compiler_rc={proc.returncode} elapsed_ns={elapsed} "
                  f"exec_audit={len(paths) if tracer else 'not-observed'}", flush=True)
            rows = [r for r in proc.stderr.splitlines() if r.startswith("cppgm semantics ")]
            if error and not semantic_failure and not rows:
                return {}, ""
            assert len(rows) == 1, (label, proc.stderr)
            fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
            stats = {k: int(fields[k]) for k in COUNTER_KEYS}
            assert all(v >= 0 for v in stats.values()), stats
            assert stats["named_jump_matches"] <= stats["named_jump_requests"], stats
            assert stats["named_jump_rejections"] <= stats["named_jump_requests"], stats
            assert stats["named_jump_cache_hits"] + stats["named_jump_cache_misses"] == stats["named_jump_requests"], stats
            print(f"{label} semantic counters: " + " ".join(f"{k}={v}" for k,v in stats.items()), flush=True)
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

        # Source-level C++23 value decay from const scalar lvalues with both
        # spellings. Observe all 1,536 typed casts, not marker presence.
        source = "void work(const int i,const unsigned u,const bool b){\n"
        source += ("  (void)auto(i); (void)auto{i}; (void)auto(u); (void)auto{u}; (void)auto(b); (void)auto{b};\n" * CAST_REPEATS)
        source += "}\n"
        cast, dump = run("decay", 23, source)
        got = Counter(re.findall(r"^\s+cast-expression prvalue (int|unsigned int|bool)$", dump, re.M))
        assert got == Counter({"int":2*CAST_REPEATS,"unsigned int":2*CAST_REPEATS,"bool":2*CAST_REPEATS}), got
        assert 6*CAST_REPEATS <= cast["expressions"] <= 24*CAST_REPEATS, cast
        assert cast["named_jump_requests"] == 0, cast
        run("old-decay", 20, "int f(int x){return auto(x);}\n",
            r"old-decay\.cpp:1:21:.*functional cast without a type", semantic_failure=False)

        # Selection alias scope, including else and same-name parent alias;
        # immediate arm and ordinary arm are independently well typed.
        source = """consteval int immediate(int x){return x+10;}
constexpr int check(int v){
  using T=long;
  if (using T=int; T(v)>0) {
    static_assert(__is_same(T,int));
    if consteval { return immediate(auto(v)); }
    else { return auto{v}; }
  } else {
    static_assert(__is_same(T,int));
  }
  static_assert(__is_same(T,long));
  return 0;
}
static_assert(check(7)==17 && check(0)==0);
"""
        for edition in (23,26,29):
            stats, _ = run(f"scope-{edition}", edition, source)
            assert stats["constant_evaluations"] > 0 and stats["named_jump_requests"] == 0, stats
        run("old-alias", 20, "void f(){if(using T=int;true){}}\n",
            r"old-alias\.cpp:1:13:.*selection alias initializer requires C\+\+23",
            semantic_failure=False)
        run("alias-escape", 23, "void f(){if(using T=int;true){} T x=1;}\n",
            r"alias-escape\.cpp:1:33:.*undeclared name", semantic_failure=False)

        # C++26 reasoned deleted declaration, ordinary overloaded selection:
        # no call of the deleted int overload. Separate actual negative for
        # a call that selects it despite the available unsigned overload.
        declarations = 'int choose(int)=delete("signed choice disabled");\nunsigned choose(unsigned);\n'
        source = declarations + "void work(unsigned u){\n" + "  choose(u);\n"*DELETED_CALLS + "}\n"
        deleted, dump = run("reasoned-delete", 26, source)
        got = re.findall(r"^\s+callee choose function of \(unsigned int\) returning unsigned int$", dump, re.M)
        assert len(got) == DELETED_CALLS, len(got)
        assert deleted["resolutions"] == DELETED_CALLS and deleted["overload_candidates"] == 2*DELETED_CALLS, deleted
        assert deleted["deleted_reason_declarations"] == 1 and deleted["deleted_reason_uses"] == 0, deleted
        run("old-delete", 23, declarations,
            r"old-delete\.cpp:1:17:.*a deleted function reason requires C\+\+26", semantic_failure=False)
        selected_deleted, _ = run("selected-deleted", 26, declarations + "int bad(){return choose(1);}\n",
            r"selected-deleted\.cpp:3:18:.*use of a deleted function: signed choice disabled")
        assert selected_deleted["deleted_reason_declarations"] == selected_deleted["deleted_reason_uses"] == 1, selected_deleted

        # One ordinary, non-executed body with many named jumps to an outer
        # lexical loop across 64 labelled loops. Requests and target work
        # are from the real analyzer, not a Python estimate or timer proxy.
        source = "void work(bool b){\n"
        source += "".join(f"L{i}: while(b){{\n" for i in range(DEPTH))
        source += ("if(b) break L0;\nif(b) continue L0;\n" * PAIRS)
        source += "}\n" * DEPTH + "}\n"
        deep, dump = run("named-jumps", 29, source)
        counts = Counter(re.findall(r"^\s+(break-statement|continue-statement) L0$",dump,re.M))
        assert counts == Counter({"break-statement":PAIRS,"continue-statement":PAIRS}), counts
        assert deep["named_jump_requests"] == deep["named_jump_matches"] == 2*PAIRS, deep
        assert deep["named_jump_rejections"] == 0, deep
        assert deep["named_jump_depth_peak"] == DEPTH, deep
        # Measured initial source walked 127 candidates per request.
        # The unchanged lexical chain now resolves once, then reuses the
        # selected statement; every jump still validates its actual kind.
        assert deep["named_jump_label_probes"] == 2*DEPTH-1, deep
        assert deep["named_jump_cache_hits"] == 2*PAIRS-1 and deep["named_jump_cache_misses"] == 1, deep

        # Distinguish actual selected targets by computed scalar results;
        # wrong binding would make these static_asserts fail. No admitted
        # Strict runtime loop is implied by ordinary semantic evaluation.
        source = """constexpr int nested(){
  int n=0;
  outer: for(int i=0;i<3;++i){
    inner: for(int j=0;j<3;++j){
      ++n;
      if(i==0) continue outer;
      if(i==1) break inner;
      break outer;
    }
    n+=10;
  }
  return n;
}
static_assert(nested()==13);
constexpr int shadow(){
  int n=0;
  same: while(true){
    if(false) break same;
    same: while(true){++n;break same;}
    n+=10;
    break same;
  }
  return n;
}
static_assert(shadow()==11);
constexpr int switch_target(){
  int n=0;
  selected: switch(1){
    case 1: while(true){++n;break selected;}
    n+=10;
  }
  return n;
}
static_assert(switch_target()==1);
"""
        targets, _ = run("named-target-values", 29, source)
        assert targets["named_jump_requests"] == targets["named_jump_matches"] == 7, targets
        assert targets["named_jump_rejections"] == 0, targets
        run("old-jump", 26,"void f(){outer: while(true){break outer;}}\n",
            r"old-jump\.cpp:1:35:.*syntax error", semantic_failure=False)
        missing, _ = run("non-enclosing",29,
            "void f(){\n  later: while(false){}\n  while(true){break later;}\n}\n",
            r"non-enclosing\.cpp:3:15:.*jump label does not name an enclosing statement",preserve=True)
        assert missing["named_jump_requests"] == missing["named_jump_rejections"] == 1, missing
        unsuitable, _ = run("continue-switch",29,
            "void f(){\n  selected: switch(0){case 0: continue selected;}\n}\n",
            r"continue-switch\.cpp:2:31:.*continue label does not name a loop")
        assert unsuitable["named_jump_requests"] == unsuitable["named_jump_rejections"] == 1, unsuitable
        shadowed, _ = run("bad-shadow",29,
            "void f(){\n  same: while(true){if(false) break same;same: {break same;}}\n}\n",
            r"bad-shadow\.cpp:2:49:.*break label does not name a loop or switch")
        assert shadowed["named_jump_requests"] == 2 and shadowed["named_jump_matches"] == shadowed["named_jump_rejections"] == 1, shadowed
        cached_switch, _ = run("cached-switch",29,
            "void f(){\n  selected: switch(0){case 0: {if(false) break selected;continue selected;}}\n}\n",
            r"cached-switch\.cpp:2:\d+:.*continue label does not name a loop")
        assert cached_switch["named_jump_requests"] == 2 and cached_switch["named_jump_matches"] == cached_switch["named_jump_rejections"] == 1, cached_switch
        assert cached_switch["named_jump_cache_hits"] == cached_switch["named_jump_cache_misses"] == 1, cached_switch
        print(f"S08_NATIVE_EDITION_TRACE_PASS typed_decay_casts={6*CAST_REPEATS} "
              f"deleted_neighbor_calls={DELETED_CALLS} named_jump_requests={2*PAIRS} label_depth={DEPTH} "
              f"label_probes={deep['named_jump_label_probes']} "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_cxc_execs={exec_count}", flush=True)

COUNTER_KEYS = ("expressions", "resolutions", "overload_candidates", "overload_viable",
                "constant_evaluations", "constant_steps", "named_jump_requests",
                "named_jump_label_probes", "named_jump_matches", "named_jump_rejections",
                "named_jump_depth_peak", "named_jump_cache_hits", "named_jump_cache_misses", "deleted_reason_declarations", "deleted_reason_uses")

if __name__ == "__main__":
    main()

