#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S12 genuine x86-64 Native and isolated reference ABI interop."""
import argparse
from collections import Counter
import json
import math
from pathlib import Path
import re
import resource
import struct
import subprocess
import tempfile
import time

REPEATS=128
STACK_BYTES=8*1024*1024

HEADER="""using U=unsigned long;
struct Mixed { double real; U integer; };
struct Wide { U first; double middle; U last; };
struct Pair { U a,b; };
struct FloatPair { double a,b; };
struct Large { U words[16]; };
static_assert(sizeof(U)==8);
static_assert(sizeof(Mixed)==16 && alignof(Mixed)==8);
static_assert(sizeof(Wide)==24 && alignof(Wide)==8);
static_assert(sizeof(Pair)==16 && sizeof(FloatPair)==16 && sizeof(Large)==128);
namespace witness {
U native_turn(int) noexcept; U native_turn(unsigned) noexcept;
U ref_turn(int) noexcept; U ref_turn(unsigned) noexcept;
struct NativeToken { U n; U get()const noexcept; };
struct RefToken { U n; U get()const noexcept; };
}
"""
GP="U a,U b,U c,U d,U e,U f,U g,U h"
FP="double a,double b,double c,double d,double e,double f,double g,double h,double i"
INTERLEAVE=",".join(sum(([f"U g{i}",f"double f{i}"] for i in range(1,8)),[])+["double f8","double f9"])
SPILL="U a,U b,U c,U d,U e,U f,Mixed v,double tail"
SIGNATURES={
    "gp":("U",GP),
    "fp":("double",FP),
    "interleave":("double",INTERLEAVE),
    "mixed":("Mixed","Mixed v,U d"),
    "wide":("Wide","Wide v,U d"),
    "pair":("Pair","Pair v"),
    "float_pair":("FloatPair","FloatPair v"),
    "spill":("double",SPILL),
    "large":("U","Large v,U delta"),
    "check":("int",""),
}
def header():
    text=HEADER+"extern \"C\" {\n"
    for prefix in ("native","ref"):
        for name,(ret,args) in SIGNATURES.items():
            text+=f"{ret} {prefix}_{name}({args}) noexcept;\n"
    return text+"}\n"

def definitions(prefix,other,token,other_token):
    body={
      "gp":"return a+2*b+3*c+4*d+5*e+6*f+7*g+8*h;",
      "fp":"return a+2*b+3*c+4*d+5*e+6*f+7*g+8*h+9*i;",
      "interleave":"return "+"+".join([f"{i}*g{i}" for i in range(1,8)]+[f"{i}*f{i}" for i in range(1,10)])+";",
      "mixed":"return Mixed{v.real+0.5,v.integer+d};",
      "wide":"return Wide{v.first+d,v.middle+0.25,v.last+2*d};",
      "pair":"return Pair{v.b+1,v.a+2};",
      "float_pair":"return FloatPair{v.b+0.25,v.a+0.5};",
      "spill":"return a+2*b+3*c+4*d+5*e+6*f+v.integer*2+v.real*4+tail;",
      "large":"return v.words[0]+3*v.words[7]+5*v.words[15]+delta;",
    }
    text='#include "abi.hpp"\n'
    for name,b in body.items():
        ret,args=SIGNATURES[name]
        text+=f'extern "C" {ret} {prefix}_{name}({args}) noexcept {{ {b} }}\n'
    text+=f"""namespace witness {{
U {prefix}_turn(int n) noexcept {{ return static_cast<U>(n)+17UL; }}
U {prefix}_turn(unsigned n) noexcept {{ return static_cast<U>(n)+101UL; }}
U {token}::get()const noexcept {{ return n+9; }}
}}
extern "C" int {prefix}_check() noexcept {{
  if({other}_gp(1,2,3,4,5,6,7,8)!=204UL || {other}_gp(8,7,6,5,4,3,2,1)!=120UL)return 0;
  if({other}_fp(0.5,1.0,1.5,2.0,2.5,3.0,3.5,4.0,4.5)!=142.5)return 0;
  if({other}_interleave(1,0.5,2,1.0,3,1.5,4,2.0,5,2.5,6,3.0,7,3.5,4.0,4.5)!=282.5)return 0;
  Mixed m={other}_mixed(Mixed{{1.25,7}},3);
  if(m.real!=1.75||m.integer!=10)return 0;
  Wide w={other}_wide(Wide{{11,2.5,19}},4);
  if(w.first!=15||w.middle!=2.75||w.last!=27)return 0;
  Pair p={other}_pair(Pair{{7,13}});
  if(p.a!=14||p.b!=9)return 0;
  FloatPair f={other}_float_pair(FloatPair{{1.25,2.5}});
  if(f.a!=2.75||f.b!=1.75)return 0;
  if({other}_spill(1,2,3,4,5,6,Mixed{{1.5,7}},0.25)!=111.25)return 0;
  Large l{{{{1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}}}};
  if({other}_large(l,3)!=108UL)return 0;
  const witness::{other_token} t{{13}};
  if(witness::{other}_turn(2)!=19UL||witness::{other}_turn(2u)!=103UL||t.get()!=22UL)return 0;
  return 1;
}}
"""
    return text

def native_source():
    src=definitions("native","ref","NativeToken","RefToken")
    src+="U repeated(){\n  Large l{{1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16}}; U sum=0;\n"
    src+="".join(f"  sum+=ref_large(l,{i}UL);\n" for i in range(REPEATS))
    src+="  return sum;\n}\n"
    src+="int main(){ if(!native_check())return 1; if(!ref_check())return 2; if(repeated()!=21568UL)return 3; return 42; }\n"
    return src

def cap_stack():
    _,hard=resource.getrlimit(resource.RLIMIT_STACK)
    if hard!=resource.RLIM_INFINITY and hard<STACK_BYTES:raise RuntimeError("hard stack limit below 8 MiB")
    resource.setrlimit(resource.RLIMIT_STACK,(STACK_BYTES,hard))

def expected_names(prefix):
    token="NativeToken" if prefix=="native" else "RefToken"
    turn=prefix+"_turn"
    result={f"_ZN7witness{len(turn)}{turn}E{i}" for i in ("i","j")}
    result.add(f"_ZNK7witness{len(token)}{token}3getEv")
    return result

def read_symbols(label,data,prefix,other):
    assert len(data)>=64 and data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    start=struct.unpack_from("<Q",data,40)[0];stride,count=struct.unpack_from("<HH",data,58)
    assert stride==64 and 0<count<0xff00 and start<=len(data) and count*stride<=len(data)-start
    headers=[struct.unpack_from("<IIQQQQIIQQ",data,start+i*stride) for i in range(count)]
    tabs=[(i,h) for i,h in enumerate(headers) if h[1]==2]
    assert len(tabs)==1
    tabnum,tab=tabs[0]
    assert tab[9]==24 and tab[5]%24==0 and 0<tab[6]<count and headers[tab[6]][1]==3
    def content(h):
        off,size=h[4:6];assert off<=len(data) and size<=len(data)-off
        return data[off:off+size]
    names=content(headers[tab[6]])
    def cstr(offset):
        assert 0<=offset<len(names)
        return names[offset:names.index(0,offset)].decode("ascii")
    entries=[(cstr(name),info&15,index,value,size) for name,info,other_info,index,value,size in
             struct.iter_unpack("<IBBHQQ",content(tab))]
    own=expected_names(prefix)|{prefix+"_"+n for n in SIGNATURES}
    foreign=expected_names(other)|{other+"_"+n for n in SIGNATURES if n!="check"}
    if prefix=="native":foreign.add("ref_check")
    defined={n for n,t,i,v,s in entries if i!=0 and t==2}
    undefined={n for n,t,i,v,s in entries if i==0}
    assert own<=defined,(label,own-defined,defined)
    assert foreign<=undefined,(label,foreign-undefined,undefined)
    for n,t,i,v,s in entries:
        if n in own:
            assert i<count and t==2 and headers[i][2]&4 and 0<s<=headers[i][5]-v,(label,n,i,v,s)
    rels=Counter()
    for h in headers:
        if h[1]!=4:continue
        assert h[6]==tabnum and 0<h[7]<count and h[9]==24 and h[5]%24==0
        for off,info,_ in struct.iter_unpack("<QQq",content(h)):
            sym,kind=info>>32,info&0xffffffff
            assert sym<len(entries) and off<=headers[h[7]][5]
            rels[entries[sym][0]]+=1
    assert all(rels[n]>0 for n in foreign),(label,foreign,rels)
    print(label+" physical symbols "+json.dumps({"definitions":sorted(own),"referenced":sorted(foreign),
        "symbol_entries":len(entries),"relocations":sum(rels.values()),"large_target_relocations":rels[other+"_large"]},sort_keys=True),flush=True)
    return rels

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--abi-unit",required=True,type=Path)
    p.add_argument("--reference-cxx",required=True,type=Path)
    audit=p.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path)
    audit.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    a=p.parse_args()
    cxc=a.compiler.resolve(strict=True);unit=a.abi_unit.resolve(strict=True)
    gcc=a.reference_cxx.resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    if a.audit_log and not tracer:p.error("--audit-log requires --strace")
    alog=a.audit_log.resolve() if a.audit_log else None
    if alog:alog.write_text("")
    profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-nostdinc",
             "-fno-exceptions","-fno-rtti","-O0"]
    native_execs=reference_execs=0
    with tempfile.TemporaryDirectory(prefix="cxc-s12-abi-") as tmp:
        work=Path(tmp)
        def run(label,argv,expect=0,error=None,reference=False):
            nonlocal native_execs,reference_execs
            log=work/(label+".exec")
            cmd=([str(tracer),"-f","-qq","-s","512","-e","trace=execve,execveat","-o",str(log),
                  "--",*argv] if tracer else argv)
            started=time.monotonic_ns()
            proc=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=120,preexec_fn=cap_stack)
            elapsed=time.monotonic_ns()-started
            paths=[]
            if tracer:
                audit_text=log.read_text()
                if alog:
                    with alog.open("a") as f:f.write(f"=== {label} (reference={reference}) ===\n{audit_text}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:(?:[^"\\])|\\.)*"),',audit_text)]
                assert paths and Path(paths[0]).resolve()==Path(argv[0]).resolve(),(label,audit_text)
                assert "execveat(" not in audit_text,(label,audit_text)
                if reference:
                    # Only the explicitly requested isolated GCC partner may
                    # run its actual C++ frontend and assembler. Never during
                    # a primary Native compile or internal link.
                    assert all(Path(q).resolve()==gcc or Path(q).name in ("cc1plus","as") or Path(q).name.endswith("-as") for q in paths),(label,audit_text)
                    assert any(Path(q).name=="cc1plus" for q in paths),(label,audit_text)
                    reference_execs+=len(paths)
                else:
                    assert all(Path(q).resolve()==Path(argv[0]).resolve() for q in paths),(label,audit_text)
                    native_execs+=len(paths)
            if error:
                assert 0<proc.returncode<126 and re.search(error,proc.stderr),(label,proc.returncode,proc.stderr)
                print(f"{label}: observed diagnostic: "+next(x for x in proc.stderr.splitlines() if re.search(error,x)),flush=True)
            else:assert proc.returncode==expect,(label,proc.returncode,proc.stderr,proc.stdout)
            assert elapsed>0
            print(f"{label}: rc={proc.returncode} elapsed_ns={elapsed} reference={reference} exec_audit={len(paths) if tracer else 'not-observed'}",flush=True)
            return proc
        def producer(label,proc):
            rows=[s for s in proc.stderr.splitlines() if s.startswith("cppgm compile stats ")]
            assert len(rows)==1,proc.stderr
            row=dict(re.findall(r"(\w+)=([^\s]+)",rows[0]))
            counts={k:int(row[k]) for k in ABI_KEYS}
            times={k:float(row[k]) for k in ("front_ms","lower_and_object_ms","select_ms","encode_ms")}
            assert all(v>=0 for v in counts.values()) and all(math.isfinite(v) and v>=0 for v in times.values()),counts
            print(label+" actual ABI producer counts "+json.dumps(counts,sort_keys=True),flush=True)
            print(label+" producer phase clocks "+json.dumps(times,sort_keys=True),flush=True)
            return counts

        direct=run("actual-abi-plan-unit",[str(unit)])
        assert "S12_CALL_ABI_TRACE_UNIT_PASS" in direct.stdout,direct.stdout
        print(direct.stdout,end="",flush=True)
        (work/"abi.hpp").write_text(header())
        (work/"native.cpp").write_text(native_source())
        (work/"partner.cpp").write_text(definitions("ref","native","RefToken","NativeToken"))

        native=producer("primary",run("primary-native",profile+["--stats","-c","native.cpp","-o","native.o"]))
        assert native["abi_layout_requests"]>=REPEATS and native["abi_layout_builds"]>0,native
        assert native["abi_layout_requests"]==native["abi_layout_hits"]+native["abi_layout_misses"],native
        assert native["abi_layout_builds"]>=native["abi_layout_misses"],native
        assert native["function_symbol_requests"]==native["function_symbol_hits"]+native["function_symbol_misses"],native
        assert native["mangled_names"]>0 and native["abi_mangle_output_bytes"]>0,native
        assert native["abi_mangle_substitution_hits"]<=native["abi_mangle_substitution_lookups"],native
        assert native["abi_memory_arguments"]==146 and native["abi_stack_parts"]==146 and native["abi_stack_bytes"]==16816,native
        assert native["abi_layout_requests"]==306 and native["abi_layout_hits"]==153 and native["abi_layout_builds"]==172,native
        # Initial actual source measured 2,126 per-object eightbyte visits:
        # every 128B MEMORY argument walked all 16 despite fixed fallback.
        # Actual small register-class objects still need their real visits.
        assert 0<native["abi_object_eightbyte_visits"]<=REPEATS,native
        assert all(native[k]>0 for k in ("abi_gpr_parts","abi_xmm_parts","abi_stack_bytes","abi_lowered_sret_results","abi_result_parts")),native
        nrels=read_symbols("primary-native",(work/"native.o").read_bytes(),"native","ref")
        assert nrels["ref_large"]==REPEATS+1,nrels
        run("typed-sret-view",profile+["-S","-emit-lowir","native.cpp","-o","native-object-view.lowir"])
        typed=(work/"native-object-view.lowir").read_text()
        for symbol in ("native_wide","ref_wide"):
            assert re.search(r"^(?:declare )?function @"+symbol+r"\([^\n]*ptr \[pass=indirect_result, alias=exclusive_result, object_bytes=24\][^\n]*obj<24x8> \[classes=memory\][^\n]*-> void",typed,re.M),symbol
        assert re.search(r"^\s+call void @ref_wide\(",typed,re.M), "actual hidden-pointer call"
        print("typed-sret-view: actual exclusive indirect result ptr24, memory arg24, void boundary, call ref_wide",flush=True)

        # Same genuine typed interface in two separately compiled Native CXC
        # translation units first; then replace only the independently
        # authored partner with the reference compiler's real object.
        partner=producer("partner-native",run("partner-native",profile+["--stats","-c","partner.cpp","-o","partner-native.o"]))
        read_symbols("partner-native",(work/"partner-native.o").read_bytes(),"ref","native")
        linker=[str(cxc),"--backend=native","--linker=cxclinker"]
        run("native-pair-link",linker+["native.o","partner-native.o","-o","native-pair"])
        run("native-pair-execute",[str(work/"native-pair")],expect=42)
        run("isolated-reference-compile",[str(gcc),"-std=c++23","-nostdinc","-fno-exceptions","-fno-rtti",
            "-fno-stack-protector","-fno-pie","-fno-asynchronous-unwind-tables","-fno-unwind-tables",
            "-O0","-c","partner.cpp","-o","partner-ref.o"],reference=True)
        read_symbols("isolated-reference",(work/"partner-ref.o").read_bytes(),"ref","native")
        run("reference-pair-link",linker+["native.o","partner-ref.o","-o","reference-pair"])
        run("reference-pair-execute",[str(work/"reference-pair")],expect=42)

        # Actual incompatible layout declaration rejected before replacing
        # an output. Never call through an invalid or mismatched ABI.
        (work/"bad-layout.cpp").write_text('#include "abi.hpp"\nstatic_assert(sizeof(Mixed)==8);\n')
        marker=b"existing ABI artifact\n";(work/"keep.o").write_bytes(marker)
        run("bad-layout",profile+["-c","bad-layout.cpp","-o","keep.o"],
            error=r"bad-layout\.cpp:2:1:.*static assertion failed")
        assert (work/"keep.o").read_bytes()==marker
        (work/"bad-linkage.cpp").write_text('extern "C" int same(int);\nextern "C" double same(double);\n')
        run("bad-linkage",profile+["-c","bad-linkage.cpp","-o","bad-linkage.o"],
            error=r"bad-linkage\.cpp:2:19:.*conflicting declaration of a C-linkage function")
        assert not (work/"bad-linkage.o").exists()
        print(f"S12_NATIVE_ABI_TRACE_PASS repeated_memory_calls={REPEATS} native_pair=42 reference_pair=42 "
              f"native_exec_audit={'passed' if tracer else 'not-observed'} observed_native_execs={native_execs} "
              f"observed_isolated_reference_execs={reference_execs}",flush=True)

ABI_KEYS=("functions","code_bytes","relocations","abi_layout_builds","abi_layout_requests","abi_layout_hits",
          "abi_layout_misses","abi_object_eightbyte_visits","abi_memory_arguments","abi_gpr_parts","abi_xmm_parts",
          "abi_stack_parts","abi_stack_bytes","abi_sret_results","abi_lowered_sret_results","abi_result_parts",
          "function_symbol_requests","function_symbol_hits","function_symbol_misses","mangled_names",
          "abi_mangle_substitution_lookups","abi_mangle_substitution_hits","abi_mangle_substitution_entries",
          "abi_mangle_output_bytes","abi_mangle_entity_references")

if __name__=="__main__":
    main()

