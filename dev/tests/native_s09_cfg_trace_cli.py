#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S09 Native typed procedural LowIR/CFG and initialization work trace."""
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
DIAMONDS = 256
SLOTS = 70
SLOT_LIMIT = 1024
ROUND_LIMIT = 4096

def cap_child_stack():
    _, hard = resource.getrlimit(resource.RLIMIT_STACK)
    if hard != resource.RLIM_INFINITY and hard < STACK_BYTES:
        raise RuntimeError("hard stack limit below 8 MiB")
    resource.setrlimit(resource.RLIMIT_STACK, (STACK_BYTES, hard))

def scalar_diamonds(unsafe=False):
    lines = ["int flow(bool b){"]
    lines += [f"  int x{i};" for i in range(SLOTS)]
    for i in range(DIAMONDS):
        name = f"x{1 + i%(SLOTS-2)}"
        lines.append(f"  if(b) {name}=1; else {name}=2;")
    # x0 and x69 remain uninitialized but unread along the long CFG,
    # in both 64-bit fact partitions. Only the final stores kill them.
    lines += ["  x0=17;", "  if(b) x69=x1;" if unsafe else "  x69=x1;"]
    lines += ["  return x69;" if unsafe else "  if(b) return x0; return x69;", "}"]
    return "\n".join(lines) + "\n", len(lines)-1

def fields(row):
    return dict(re.findall(r"(\w+)=([^\s]+)",row))

def measure_cfg(text):
    functions = {}
    for m in re.finditer(r"(?ms)^function @([^\s(]+)\([^\n]*\{\n(.*?)^}",text):
        name, body = m.groups()
        assert name not in functions, name
        blocks = {}
        for b in re.finditer(r"(?ms)^  block \^([^\s:]+):\n(.*?)(?=^  block \^|\Z)",body):
            label, code = b.groups()
            assert label not in blocks, label
            instructions = [line.strip() for line in code.splitlines() if line.strip()]
            assert instructions, (name,label)
            blocks[label] = instructions
        assert "entry" in blocks, (name,blocks)
        edges = []
        opcodes = Counter()
        for label, instructions in blocks.items():
            for i, instruction in enumerate(instructions):
                op = (instruction.split(" = ",1)[-1]).split()[0]
                opcodes[op] += 1
                if op in ("jump","branch","switch","return","unreachable"):
                    assert i == len(instructions)-1, (name,label,instruction)
            term = instructions[-1]
            op = term.split()[0]
            assert op in ("jump","branch","switch","return","unreachable"), (name,label,term)
            targets = re.findall(r"\^([^\s,:]+)",term)
            assert all(t in blocks for t in targets), (name,label,targets)
            if op=="jump": assert len(targets)==1, term
            if op=="branch": assert len(targets)==2, term
            edges.extend((label,t) for t in targets)
        functions[name]=(blocks,edges,opcodes)
    assert functions, text[:2000]
    return functions

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--lowir",required=True,type=Path)
    audit = p.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path)
    audit.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    a=p.parse_args()
    cxc=a.compiler.resolve(strict=True)
    lowir=a.lowir.resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    if a.audit_log and not tracer: p.error("--audit-log requires --strace")
    audit_log=a.audit_log.resolve() if a.audit_log else None
    if audit_log: audit_log.write_text("")
    profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-nostdinc"]
    emitter=[str(cxc),"emit","lowir",*profile[1:],"--validate","--stats","-O0"]
    exec_counts=Counter()
    with tempfile.TemporaryDirectory(prefix="cxc-s09-cfg-") as tmp:
        work=Path(tmp)
        def run(label,argv,expected=None):
            logfile=work/(label+".exec")
            cmd=([str(tracer),"-f","-qq","-s","512","-e","trace=execve,execveat","-o",str(logfile),
                  "--",*argv] if tracer else argv)
            t0=time.monotonic_ns()
            proc=subprocess.run(cmd,cwd=work,text=True,capture_output=True,timeout=120,preexec_fn=cap_child_stack)
            elapsed=time.monotonic_ns()-t0
            paths=[]
            if tracer:
                trace=logfile.read_text()
                if audit_log:
                    with audit_log.open("a") as f: f.write(f"=== {label} ===\n{trace}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:(?:[^"\\])|\\.)*"),',trace)]
                assert paths and all(Path(path).resolve()==Path(argv[0]).resolve() for path in paths), (label,trace)
                assert "execveat(" not in trace, (label,trace)
                exec_counts[Path(argv[0]).name]+=len(paths)
            if expected:
                assert 0<proc.returncode<126 and re.search(expected,proc.stderr), (label,proc.returncode,proc.stderr)
                print(f"{label}: observed diagnostic: "+next(s for s in proc.stderr.splitlines() if re.search(expected,s)),flush=True)
            else:
                assert proc.returncode==0,(label,proc.returncode,proc.stderr,proc.stdout)
            assert elapsed>0
            print(f"{label}: rc={proc.returncode} elapsed_ns={elapsed} exec_audit={len(paths) if tracer else 'not-observed'}",flush=True)
            return proc
        def check_stats(label,proc,prefix,numbers,phases):
            rows=[s for s in proc.stderr.splitlines() if s.startswith(prefix)]
            assert len(rows)==1,(label,proc.stderr)
            row=fields(rows[0])
            sizes={k:int(row[k]) for k in numbers}
            assert all(v>=0 for v in sizes.values()),sizes
            for k in phases:
                v=float(row[k])
                assert math.isfinite(v) and v>=0,(k,row)
            print(f"{label} producer counters: "+" ".join(f"{k}={v}" for k,v in sizes.items())+
                  " "+" ".join(f"{k}={row[k]}" for k in phases),flush=True)
            return sizes

        source,_=scalar_diamonds()
        (work/"flow.cpp").write_text(source)
        (work/"control.cpp").write_text("""int control(int n){
  int x=0;
  for(int i=0;i<3;++i){
    switch(n){case 0: continue; case 1: x=7; break; default: x=9;}
    if(n==2) break;
  }
  return n?x:17;
}
""")
        # Real source -> typed AST -> validated unoptimized LowIR. Distinct
        # source units and genuine labelled terminator edges, no machine code.
        emitted=run("emit",emitter+["flow.cpp","control.cpp","-o","typed.lowir"])
        emit=check_stats("emit",emitted,"cppgm lowir stats:",
             ("units","functions","instructions","blocks","slots","lowir_arena_bytes","peak_rss_kb"),
             ("front_ms","lower_ms","write_ms"))
        assert emit["units"]==2 and emit["functions"]==2,emit
        text=(work/"typed.lowir").read_text()
        cfg=measure_cfg(text)
        assert set(cfg)=={"flow","control"},cfg.keys()
        flow_blocks,flow_edges,flow_ops=cfg["flow"]
        assert flow_ops["branch"]==DIAMONDS+1 and flow_ops["store"]>=2*DIAMONDS,flow_ops
        assert flow_ops["return"]==2 and flow_ops["load"]>=DIAMONDS,flow_ops
        control_blocks,control_edges,control_ops=cfg["control"]
        assert control_ops["switch"]==1 and control_ops["branch"]>=2,control_ops
        assert any(a.startswith("for_iter") and b.startswith("for_cond") for a,b in control_edges),control_edges
        assert any(a.startswith("switch_case") and b.startswith("for_iter") for a,b in control_edges),control_edges
        total_blocks=sum(len(b) for b,_,_ in cfg.values())
        total_edges=sum(len(e) for _,e,_ in cfg.values())
        total_insts=sum(sum(o.values()) for _,_,o in cfg.values())
        assert 3*DIAMONDS<=total_blocks<=4*DIAMONDS+64,(total_blocks,total_edges)
        assert len(flow_edges)>=4*DIAMONDS,(len(flow_edges),flow_ops)
        print(f"emitted graph functions=2 blocks={total_blocks} edges={total_edges} instructions={total_insts} "
              f"diamonds={DIAMONDS} typed_flow_loads={flow_ops['load']} typed_flow_stores={flow_ops['store']}",flush=True)

        # Read the actual emitted product, validate its graph and canonical
        # writer output; confirm producer shapes, not merely existence.
        parsed=run("roundtrip",[str(lowir),"--stats","-o","roundtrip.lowir","typed.lowir"])
        read=check_stats("roundtrip",parsed,"lowir stats:",
             ("source_bytes","functions","blocks","instructions","temps","extra_operands","peak_rss_kb"),
             ("parse_ms","validate_ms","build_ms","write_ms"))
        assert read["functions"]==2 and read["blocks"]==total_blocks and read["instructions"]==total_insts,read
        # Lowering's block creation counter excludes the entry block of each
        # function; reader and emitted CFG count all physical blocks.
        assert emit["instructions"]==total_insts and emit["blocks"]+emit["functions"]==total_blocks,emit
        assert read["source_bytes"]==len(text.encode()),read
        assert measure_cfg((work/"roundtrip.lowir").read_text())==cfg,"LowIR roundtrip changed typed CFG"

        phi="""function @choose(%condition : i1) -> i32 {
  block ^entry:
    branch %condition, ^left, ^right
  block ^left:
    %a = const i32 17
    jump ^join
  block ^right:
    %b = const i32 42
    jump ^join
  block ^join:
    %result = phi i32 [^left: %a, ^right: %b]
    return i32 %result
}
"""
        (work/"phi.lowir").write_text(phi)
        run("valid-phi",[str(lowir),"-o","valid-phi.lowir","phi.lowir"])
        phicfg=measure_cfg((work/"valid-phi.lowir").read_text())["choose"]
        assert len(phicfg[0])==len(phicfg[1])==4 and phicfg[2]["phi"]==1,phicfg
        (work/"dangling.lowir").write_text("function @bad() -> i32 {\n  block ^entry:\n    jump ^missing\n}\n")
        run("dangling-target",[str(lowir),"-o","dangling-out.lowir","dangling.lowir"],
            r"undefined or invalid block target at dangling\.lowir:3\b")
        assert not (work/"dangling-out.lowir").exists()
        (work/"bad-phi.lowir").write_text(phi.replace(", ^right: %b",""))
        marker=b"existing user artifact\n"
        (work/"keep.lowir").write_bytes(marker)
        run("missing-phi-predecessor",[str(lowir),"-o","keep.lowir","bad-phi.lowir"],
            r"phi must name every ordinary predecessor exactly once.*at bad-phi\.lowir:11\b")
        assert (work/"keep.lowir").read_bytes()==marker

        # Native Strict separately proves initialized reads on its actual
        # closed scalar lowering. No object requested for positive.
        def strict(label,src,expected=None,artifact=None):
            f=work/(label+".cpp"); f.write_text(src)
            report=work/(label+".jsonl")
            route=["-fsyntax-only"] if artifact is None else ["-c","-o",artifact]
            proc=run(label,profile+["--strict","-O0",*route,f.name,"--safety-report="+report.name],expected)
            rows=[json.loads(r) for r in report.read_text().splitlines()]
            policy,summary=rows[0],rows[-1]
            assert policy["frontend"]=="CXCfronted" and policy["scope"]=="native-runtime-scope-v1",rows
            assert policy["fullStrict"] is False and summary["unsafe"]==0,rows
            assert summary["accepted"]==(expected is None),rows
            keys=("functions","initializedFunctions","initializationPartitions","cfgBlocks","cfgInstructions",
                  "cfgNodes","cfgEdges","cfgWorkSteps","cfgEdgeWorkSteps","cfgRounds",
                  "cfgScheduleNodeSteps","cfgScheduleEdgeSteps",
                  "validatedLowIR","loopProofChecks","controlTransferChecks")
            print(f"{label} actual Strict summary: "+json.dumps({k:summary[k] for k in keys},sort_keys=True),flush=True)
            for row in rows[1:-1]: print(f"{label} actual Strict finding: "+json.dumps(row,sort_keys=True),flush=True)
            return summary,rows

        positive,_=strict("initialized",source)
        assert positive["functions"]==positive["initializedFunctions"]==1 and positive["validatedLowIR"],positive
        assert positive["initializationPartitions"]==2,positive
        assert positive["cfgNodes"]==2*(positive["cfgInstructions"]+1),positive
        assert positive["cfgEdges"]>=positive["cfgNodes"]-2,positive
        assert positive["cfgBlocks"]>=3*DIAMONDS and positive["cfgInstructions"]>=6*DIAMONDS,positive
        assert positive["cfgNodes"]==3096 and positive["cfgEdges"]==3606,positive
        assert positive["cfgRounds"]==2056 and positive["cfgRounds"]<=ROUND_LIMIT*2,positive
        # The initial measured all-node sweeps did 3,182,688 transfers and
        # 3,706,968 edge reads. The unchanged source must retain the actual
        # logical synchronous rounds while only evaluating an active frontier.
        work_bound=8*(positive["cfgNodes"]+positive["cfgEdges"])
        assert 0<positive["cfgWorkSteps"]<=work_bound,positive
        assert 0<positive["cfgEdgeWorkSteps"]<=work_bound,positive
        total_work_keys=("cfgWorkSteps","cfgEdgeWorkSteps","cfgScheduleNodeSteps","cfgScheduleEdgeSteps")
        assert all(type(positive[k]) is int and positive[k]>0 for k in total_work_keys),positive
        assert sum(positive[k] for k in total_work_keys)<=2*work_bound,positive
        assert 0<positive["cfgWorkSteps"]<=positive["cfgNodes"]*positive["cfgRounds"],positive
        assert 0<positive["cfgEdgeWorkSteps"]<=positive["cfgEdges"]*positive["cfgRounds"],positive
        unsafe,line=scalar_diamonds(True)
        negative,rows=strict("unsafe-merge",unsafe,
            rf"unsafe-merge\.cpp:{line}:10.*\[CXN1003\].*possibly uninitialized scalar read: x69",
            "unsafe.o")
        assert not (work/"unsafe.o").exists()
        assert negative["validatedLowIR"] and negative["initializationPartitions"]==2,negative
        assert negative["cfgNodes"]==3094 and negative["cfgEdges"]==3606 and negative["cfgRounds"]==2060,negative
        negative_bound=8*(negative["cfgNodes"]+negative["cfgEdges"])
        assert 0<negative["cfgWorkSteps"]<=negative_bound and 0<negative["cfgEdgeWorkSteps"]<=negative_bound,negative
        assert all(type(negative[k]) is int and negative[k]>0 for k in total_work_keys),negative
        assert sum(negative[k] for k in total_work_keys)<=2*negative_bound,negative
        assert any(r.get("code")=="CXN1003" and r.get("line")==line and "x69" in r.get("message","") for r in rows),rows

        # Actual 1,024 scalar fact capacity (16 partitions): a 1,025th
        # declaration must reject before materializing the solver graphs.
        src="int resource(){\n"+"".join(f"  int s{i}=0;\n" for i in range(SLOT_LIMIT+1))+"  return s1024;\n}\n"
        (work/"keep.o").write_bytes(marker)
        limit,rows=strict("slot-limit",src,
            r"slot-limit\.cpp:1:1.*\[CXN0001\].*Native Strict initialization work budget exceeded",
            "keep.o")
        assert (work/"keep.o").read_bytes()==marker
        assert limit["initializationPartitions"]==0 and limit["cfgNodes"]==0,limit
        assert all(limit[k]==0 for k in total_work_keys),limit
        print(f"S09_NATIVE_CFG_TRACE_PASS diamonds={DIAMONDS} slots={SLOTS} "
              f"typed_blocks={total_blocks} typed_edges={total_edges} typed_instructions={total_insts} "
              f"strict_nodes={positive['cfgNodes']} strict_edges={positive['cfgEdges']} "
              f"work_steps={positive['cfgWorkSteps']} edge_work_steps={positive['cfgEdgeWorkSteps']} "
              f"schedule_node_work={positive['cfgScheduleNodeSteps']} schedule_edge_work={positive['cfgScheduleEdgeSteps']} "
              f"rounds={positive['cfgRounds']} resource_slots={SLOT_LIMIT+1} "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_execs={dict(exec_counts)}",flush=True)

if __name__=="__main__":
    main()

