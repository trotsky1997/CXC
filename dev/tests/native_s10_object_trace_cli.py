#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S10 Native object layout, overlapping subobject identity, lifetime and typed LowIR trace."""
import argparse
import json
import math
from pathlib import Path
import re
import resource
import subprocess
import tempfile
import time

STACK_BYTES=8*1024*1024
EMPTY_FIELDS=512
FIELD_COUNT=70
LAYOUT_WORK_LIMIT=1<<20

def cap_stack():
    _,hard=resource.getrlimit(resource.RLIMIT_STACK)
    if hard!=resource.RLIM_INFINITY and hard<STACK_BYTES:
        raise RuntimeError("hard stack limit below 8 MiB")
    resource.setrlimit(resource.RLIMIT_STACK,(STACK_BYTES,hard))

def fields(row):
    return dict(re.findall(r"(\w+)=([^\s]+)",row))

LIFETIME="""struct Log {
  int& trace;
  int digit;
  constexpr Log(int& t,int d) noexcept : trace(t),digit(d) { trace=trace*10+digit; }
  constexpr ~Log() noexcept { trace=trace*10+digit; }
};
struct Both {
  Log first;
  Log second;
  constexpr Both(int& t) noexcept : first(t,1),second(t,2) {}
};
constexpr int lifetime(){
  int t=0;
  { Both b(t); }
  return t;
}
static_assert(lifetime()==1221);
"""
POLYMORPHIC="""struct Base {
  int value;
  constexpr Base(int n) noexcept : value(n) {}
  virtual constexpr int get()const noexcept { return value+1; }
};
struct Derived:Base {
  int extra;
  constexpr Derived(int n,int e) noexcept : Base(n),extra(e){}
  constexpr int get()const noexcept override { return value+extra; }
};
constexpr int read(const Base& b) noexcept { return b.get(); }
constexpr int slicing(){
  Derived d(5,10);
  Base b=d;
  return read(b)*100+read(d)*10+d.Base::get();
}
static_assert(slicing()==756);
"""
RUNTIME=LIFETIME+POLYMORPHIC+"""struct Pair {
  int first;
  int second;
  Pair(int a,int b) noexcept : first(a),second(b){}
};
int main(){
  int t=0;
  { Both b(t); if(t!=12)return 1; }
  if(t!=1221)return 2;
  Pair p(17,25); Pair q=p; q.second=24;
  if(p.first!=17||p.second!=25||q.first!=17||q.second!=24)return 3;
  Derived d(5,10); Base b=d;
  if(read(b)!=6||read(d)!=15||d.Base::get()!=6)return 4;
  return 42;
}
"""
LOWIR_SOURCE=LIFETIME+POLYMORPHIC+"""int use_objects(){
  int t=0;
  { Both b(t); }
  Derived d(5,10); Base b=d;
  return t+read(b)+read(d);
}
Derived* runtime_downcast(Base* value){return dynamic_cast<Derived*>(value);}
"""

def flat_fields(unsafe=False):
    lines=["struct Fields{"]+[f"  int f{i};" for i in range(FIELD_COUNT)]+["};","int read_field(bool c){",
           "  Fields a;","  a.f0=17;"]
    lines += ["  if(c)a.f69=42;" if unsafe else "  if(c)a.f69=42;else a.f69=41;",
              "  return a.f69;","}"]
    return "\n".join(lines)+"\n",len(lines)-1

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--lowir",required=True,type=Path)
    audit=p.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path)
    audit.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    a=p.parse_args()
    cxc=a.compiler.resolve(strict=True);lowir=a.lowir.resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    if a.audit_log and not tracer:p.error("--audit-log requires --strace")
    audit_log=a.audit_log.resolve() if a.audit_log else None
    if audit_log:audit_log.write_text("")
    profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-nostdinc"]
    emit_sem=[str(cxc),"emit","semantics",*profile[1:],"--stats"]
    emit_ir=[str(cxc),"emit","lowir",*profile[1:],"--validate","--stats","-O0"]
    observed=0
    with tempfile.TemporaryDirectory(prefix="cxc-s10-class-") as tmp:
        work=Path(tmp)
        def run(label,argv,error=None,exit_status=0):
            nonlocal observed
            logfile=work/(label+".exec")
            cmd=([str(tracer),"-f","-qq","-s","512","-e","trace=execve,execveat","-o",str(logfile),
                  "--",*argv] if tracer else argv)
            t0=time.monotonic_ns()
            proc=subprocess.run(cmd,cwd=work,text=True,capture_output=True,timeout=120,preexec_fn=cap_stack)
            elapsed=time.monotonic_ns()-t0
            paths=[]
            if tracer:
                trace=logfile.read_text()
                if audit_log:
                    with audit_log.open("a") as f:f.write(f"=== {label} ===\n{trace}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:(?:[^"\\])|\\.)*"),',trace)]
                assert paths and all(Path(path).resolve()==Path(argv[0]).resolve() for path in paths),(label,trace)
                assert "execveat(" not in trace,(label,trace)
                observed+=len(paths)
            if error:
                assert 0<proc.returncode<126 and re.search(error,proc.stderr),(label,proc.returncode,proc.stderr)
                print(f"{label}: observed diagnostic: "+next(s for s in proc.stderr.splitlines() if re.search(error,s)),flush=True)
            else:
                assert proc.returncode==exit_status,(label,proc.returncode,proc.stderr,proc.stdout)
            assert elapsed>0
            print(f"{label}: rc={proc.returncode} elapsed_ns={elapsed} exec_audit={len(paths) if tracer else 'not-observed'}",flush=True)
            return proc
        def stats(label,proc,prefix,numbers,phases=()):
            rows=[s for s in proc.stderr.splitlines() if s.startswith(prefix)]
            assert len(rows)==1,(label,proc.stderr)
            row=fields(rows[0]);nums={k:int(row[k]) for k in numbers}
            assert all(v>=0 for v in nums.values()),nums
            for k in phases:
                v=float(row[k]);assert math.isfinite(v) and v>=0,(k,row)
            print(f"{label} actual producer counters: "+" ".join(f"{k}={v}" for k,v in nums.items())+
                 " "+" ".join(f"{k}={row[k]}" for k in phases),flush=True)
            return nums
        def semantic(label,source,error=None,keep=False):
            src=work/(label+".cpp");dst=work/(label+".sema");src.write_text(source)
            marker=b"existing object model output\n"
            if keep:dst.write_bytes(marker)
            proc=run(label,emit_sem+[src.name,"-o",dst.name],error)
            if error:
                assert dst.read_bytes()==marker if keep else not dst.exists(),label
            else:
                assert dst.stat().st_size>0,label
            nums=stats(label,proc,"cppgm semantics ",SEMANTIC_KEYS)
            assert nums["class_layout_requests"]==nums["class_layout_hits"]+nums["class_layout_misses"],nums
            if not error:
                stats(label,proc,"cppgm stats ",("semantic_arena_bytes","peak_rss_kb"),
                      ("parse_ms","analyze_ms","print_ms"))
            return nums,dst.read_text() if not error else ""

        # Actual same-type empty subobjects must have distinct addresses even
        # when potentially overlapping. Every written offset is asserted in
        # the real Native constant evaluator; aliases must reuse layout facts.
        source="struct E{}; struct F{};\nstruct Many{\n"
        source+="".join(f"  [[no_unique_address]] E e{i};\n" for i in range(EMPTY_FIELDS))
        source+="  [[no_unique_address]] F f; int payload;\n};\n"
        source+="using Alias=Many;\n"
        for i in range(EMPTY_FIELDS):
            source+=f"static_assert(__builtin_offsetof(Many,e{i})=={i});\n"
            source+="static_assert(sizeof(Alias)==512 && alignof(Many)==4);\n"
        source+="static_assert(__builtin_offsetof(Many,f)==0 && __builtin_offsetof(Many,payload)==0);\n"
        source+="""struct Mixed {
  [[no_unique_address]] E first;
  [[no_unique_address]] F other;
  [[no_unique_address]] E second;
  alignas(8) [[no_unique_address]] E aligned;
  [[no_unique_address]] E hole;
  int payload;
};
static_assert(__builtin_offsetof(Mixed,first)==0);
static_assert(__builtin_offsetof(Mixed,other)==0);
static_assert(__builtin_offsetof(Mixed,second)==1);
static_assert(__builtin_offsetof(Mixed,aligned)==8);
static_assert(__builtin_offsetof(Mixed,hole)==2);
static_assert(__builtin_offsetof(Mixed,payload)==0);
static_assert(sizeof(Mixed)==16 && alignof(Mixed)==8);
"""
        layout,_=semantic("overlap-layout",source)
        assert layout["class_layout_requests"]>=EMPTY_FIELDS and layout["class_layout_builds"]<=8,layout
        assert layout["class_layout_hits"]>=EMPTY_FIELDS,layout
        assert layout["class_layout_fields"]>=EMPTY_FIELDS+8,layout
        # Initial actual repeated conflict walk was 131,852 candidate checks
        # and 170,369 table slot inspections for this identical source.
        # Same-type contiguous empty-prefix placement avoids rescanning it,
        # but each real candidate is still checked and charged.
        assert 0<layout["empty_layout_conflict_checks"]<=8*EMPTY_FIELDS,layout
        assert 0<layout["empty_layout_probes"]<=64*EMPTY_FIELDS,layout
        assert layout["layout_work_steps"]>=layout["empty_layout_conflict_checks"],layout

        # Alternate two distinct types so no contiguous same-type prefix
        # can be reused across placements. This specifically exercises the
        # new actual direct-candidate budget; no unbounded initial run.
        budget_source="struct E{}; struct F{};\nstruct Alternating{\n"
        for i in range(1050):
            budget_source+=f"  [[no_unique_address]] E e{i}; [[no_unique_address]] F f{i};\n"
        budget_source+="};\nint probe(){return sizeof(Alternating)==0;}\n"
        budget,_=semantic("layout-budget",budget_source,
            r"layout-budget\.cpp:1054:20:.*class layout needs more work than this implementation allows",keep=True)
        assert budget["layout_work_steps"]==LAYOUT_WORK_LIMIT and budget["empty_layout_conflict_checks"]==LAYOUT_WORK_LIMIT+1,budget

        # A genuine impossible layout (original PA11 resource shape), and
        # an ambiguous inherited member must not publish semantic output.
        semantic("size-overflow",
            "struct C0 { long v[1L << 59]; };\nstruct C1 { C0 a; C0 b; };\n"
            "struct C2 { C1 a; C1 b; };\nint f(){return sizeof(C2)==0;}\n",
            r"size-overflow\.cpp:4:16:.*a class too large \(its size reaches 2\^60 bytes\)",keep=True)
        semantic("ambiguous-base",
            "struct A{int value;}; struct L:A{}; struct R:A{}; struct D:L,R{};\n"
            "int f(D& d){return d.value;}\n",r"ambiguous-base\.cpp:2:22:.*a non-static member of an ambiguous base class subobject")

        # Actual ordinary typed ctor/dtor, base slicing, virtual dispatch
        # and genuine RTTI dynamic cast helper declaration. No substitute
        # runtime for RTTI; the runtime below requests no RTTI explicitly.
        (work/"objects.cpp").write_text(LOWIR_SOURCE)
        typed=run("objects-lowir",emit_ir+["objects.cpp","-o","objects.lowir"])
        sizes=stats("objects-lowir",typed,"cppgm lowir stats:",
                    ("units","functions","instructions","blocks","slots","virtual_slots","vtables",
                     *SEMANTIC_KEYS),
                    ("front_ms","lower_ms","write_ms"))
        ir=(work/"objects.lowir").read_text()
        assert sizes["units"]==1 and sizes["functions"]>=8 and sizes["virtual_slots"]>=2 and sizes["vtables"]>=2,sizes
        assert sizes["constant_evaluations"]>=2 and sizes["constant_steps"]>0,sizes
        assert "projection=field" in ir and "__dynamic_cast" in ir and "role=dynamic_cast" in ir,ir
        assert re.search(r"global @\w*Base\w*__vtable",ir) and re.search(r"global @\w*Derived\w*__vtable",ir),ir
        assert re.search(r"call\s+i32\s+%[^(\s]+\(",ir),ir  # indirect typed virtual call
        assert re.search(r"call void @\w*Log\w*\(",ir),ir
        reread=run("objects-roundtrip",[str(lowir),"--stats","-o","objects-roundtrip.lowir","objects.lowir"])
        read_stats=stats("objects-roundtrip",reread,"lowir stats:",
                         ("functions","blocks","instructions","source_bytes","peak_rss_kb"),
                         ("parse_ms","validate_ms","write_ms"))
        assert read_stats["source_bytes"]==len(ir.encode()) and read_stats["instructions"]==sizes["instructions"],read_stats
        # Canonical text preserves all typed constructor/destructor/call,
        # projection and RTTI declarations from the producer.
        assert (work/"objects-roundtrip.lowir").read_text()==ir,"object LowIR roundtrip changed"

        # Genuine existing native execution of nonthrowing ordinary object
        # behavior, with RTTI explicitly disabled; no host linker or compiler.
        (work/"runtime.cpp").write_text(RUNTIME)
        run("runtime-compile",profile+["-fno-exceptions","-fno-rtti","-O0","-c","runtime.cpp","-o","runtime.o"])
        assert (work/"runtime.o").read_bytes()[:4]==b"\x7fELF"
        run("runtime-link",[str(cxc),"--backend=native","--linker=cxclinker","runtime.o","-o","runtime"])
        run("runtime-execute",[str(work/"runtime")],exit_status=42)

        def strict(label,source,expected=None,object_name=None):
            f=work/(label+".cpp");f.write_text(source);r=work/(label+".jsonl")
            route=["-fsyntax-only"] if not object_name else ["-c","-o",object_name]
            run(label,profile+["--strict","-O0",*route,f.name,"--safety-report="+r.name],expected)
            rows=[json.loads(x) for x in r.read_text().splitlines()]
            policy,summary=rows[0],rows[-1]
            assert policy["frontend"]=="CXCfronted" and policy["scope"]==STRICT_SCOPE,rows
            assert policy["fullStrict"] is False and summary["unsafe"]==0,rows
            assert summary["accepted"]==(expected is None),rows
            print(f"{label} actual Strict summary: "+json.dumps(summary,sort_keys=True),flush=True)
            for row in rows[1:-1]:print(f"{label} actual Strict finding: "+json.dumps(row,sort_keys=True),flush=True)
            return summary,rows
        src,_=flat_fields()
        positive,_=strict("field-init",src)
        assert positive["initializedFunctions"]==positive["functions"]==1 and positive["validatedLowIR"],positive
        assert positive["initializationPartitions"]==2,positive
        assert positive["objectMemoryRegions"]==FIELD_COUNT and positive["objectFieldReads"]==1 and positive["objectFieldWrites"]==3,positive
        src,line=flat_fields(True)
        negative,rows=strict("field-uninit",src,
            rf"field-uninit\.cpp:{line}:10 .*\[CXN1003\].*possibly uninitialized scalar read: a\.f69", "field-uninit.o")
        assert not (work/"field-uninit.o").exists()
        assert negative["validatedLowIR"] and negative["initializationPartitions"]==2,negative
        assert negative["objectMemoryRegions"]==FIELD_COUNT and negative["objectFieldReads"]==1 and negative["objectFieldWrites"]==2,negative
        assert any(row.get("code")=="CXN1003" and row.get("line")==line for row in rows),rows
        strict("virtual-unknown", "struct B{virtual int get()const;};\nint f(const B& b){return b.get();}\n",
               r"virtual-unknown\.cpp:[12]:\d+.*\[CXN0001\]", "virtual-unknown.o")
        assert not (work/"virtual-unknown.o").exists()
        print(f"S10_NATIVE_OBJECT_TRACE_PASS empty_fields={EMPTY_FIELDS} layout_requests={layout['class_layout_requests']} "
              f"layout_builds={layout['class_layout_builds']} empty_conflict_checks={layout['empty_layout_conflict_checks']} "
              f"empty_probes={layout['empty_layout_probes']} strict_fields={FIELD_COUNT} runtime_exit=42 "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_execs={observed}",flush=True)

SEMANTIC_KEYS=("class_layout_requests","class_layout_hits","class_layout_misses","class_layout_builds","class_layout_dependency_visits","class_layout_fields",
               "class_layout_bases","layout_work_steps","empty_layout_probes","empty_layout_conflict_checks",
               "constant_evaluations","constant_steps","base_steps","virtual_slots",
               "virtual_slot_requests","virtual_slot_hits","virtual_slot_builds")
STRICT_SCOPE="native-runtime-scope-v1"

if __name__=="__main__":
    main()

