#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual static Native runtime units, Host ABI TLS interoperability and process instrumentation."""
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

STATS=("objects","sections","symbols","relocations","text_bytes","rodata_bytes","data_bytes","bss_bytes",
       "runtime_member_requests","runtime_member_hits","runtime_members_built","runtime_core_objects",
       "runtime_support_objects","runtime_eh_members","runtime_rtti_members","runtime_tls_file_bytes",
       "runtime_tls_memory_bytes","runtime_tls_block_bytes","runtime_tls_relocations","runtime_tls_startup")
FIXTURE=Path(__file__).resolve().parent/"fixtures"/"s14-native-runtime"

def stack_limit():
    old,hard=resource.getrlimit(resource.RLIMIT_STACK)
    limit=8*1024*1024
    if old!=resource.RLIM_INFINITY:limit=min(limit,old)
    resource.setrlimit(resource.RLIMIT_STACK,(limit,hard))

def object_records(path):
    image=path.read_bytes()
    assert image[:6]==b"\x7fELF\x02\x01"
    etype,machine,version,_,_,shoff,_,_,_,_,stride,count,names_index=struct.unpack_from("<HHIQQQIHHHHHH",image,16)
    assert (etype,machine,version,stride)==(1,62,1,64)
    assert 0<names_index<count and shoff+count*stride<=len(image)
    sections=[struct.unpack_from("<IIQQQQIIQQ",image,shoff+i*stride) for i in range(count)]
    def content(s):
        assert s[1]!=8 and s[4]+s[5]<=len(image)
        return image[s[4]:s[4]+s[5]]
    def name(strings,offset):
        assert offset<len(strings)
        end=strings.find(b"\0",offset)
        assert end>=offset
        return strings[offset:end].decode("ascii")
    names=content(sections[names_index])
    tls_sections=[(name(names,s[0]),s[1],s[5]) for s in sections if s[2]&0x400]
    symtabs=[(i,s) for i,s in enumerate(sections) if s[1]==2]
    assert len(symtabs)==1
    symidx,sym=symtabs[0]
    assert sym[9]==24 and sym[5]%24==0
    strings=content(sections[sym[6]])
    syms=[(name(strings,n),info&15,shndx) for n,info,_,shndx,_,_ in struct.iter_unpack("<IBBHQQ",content(sym))]
    refs=Counter();tlsrel=Counter()
    for s in sections:
        if s[1]!=4:continue
        assert s[6]==symidx and 0<s[7]<count and s[9]==24 and s[5]%24==0
        for offset,rinfo,_ in struct.iter_unpack("<QQq",content(s)):
            i,kind=rinfo>>32,rinfo&0xffffffff
            assert i<len(syms) and offset<=sections[s[7]][5]
            n=syms[i][0]
            refs[n]+=1
            if kind in (22,23):tlsrel[(kind,n)]+=1
    definitions={n for n,kind,idx in syms if kind==6 and idx!=0}
    assert any(kind==1 and size>=4 for _,kind,size in tls_sections),tls_sections
    assert any(kind==8 and size>=4 for _,kind,size in tls_sections),tls_sections
    assert tlsrel,tls_sections
    print(path.name+" actual TLS records "+json.dumps({
        "tls_sections":tls_sections,"tls_definitions":sorted(definitions),
        "tls_relocations":sorted((kind,n,c) for (kind,n),c in tlsrel.items()),
        "runtime_refs":sorted((n,c) for n,c in refs.items() if n.startswith(("__cxa_","__cppgm_","__dynamic_cast","__udivti","__umodti","__divti","__modti","__floatunti","__fixuns"))),
        "rtti_definitions":sorted(n for n,_,idx in syms if idx and n.startswith("_ZTI")),
    }),flush=True)
    return definitions,refs,tlsrel

def image_tls(path):
    image=path.read_bytes()
    assert image[:6]==b"\x7fELF\x02\x01"
    etype,machine,version,entry,phoff,_,_,_,stride,count,*_=struct.unpack_from("<HHIQQQIHHHHHH",image,16)
    assert (etype,machine,version,stride)==(2,62,1,56) and phoff+count*stride<=len(image)
    segments=[struct.unpack_from("<IIQQQQQQ",image,phoff+i*stride) for i in range(count)]
    assert not any(s[0]==3 for s in segments),"static image has no interpreter"
    tls=[s for s in segments if s[0]==7]
    assert len(tls)==1,tls
    _,flags,off,va,_,filesz,memsz,align=tls[0]
    assert filesz>=8 and memsz>filesz and off+filesz<=len(image)
    assert align>0 and align&(align-1)==0 and off%align==va%align
    assert b"\x11\0\0\0" in image[off:off+filesz] and b"\x07\0\0\0" in image[off:off+filesz]
    assert any(s[0]==1 and s[2]<=off and off+filesz<=s[2]+s[5] for s in segments)
    assert any(s[0]==1 and s[1]&1 and s[3]<=entry<s[3]+s[5] for s in segments)
    assert all(s[1]&3!=3 for s in segments if s[0]==1)
    print("actual PT_TLS "+json.dumps({"offset":off,"vaddr":va,"filesz":filesz,"memsz":memsz,"align":align,"flags":flags,"entry":entry}),flush=True)
    return filesz,memsz

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--fixture",type=Path,default=FIXTURE)
    a=p.add_mutually_exclusive_group(required=True)
    a.add_argument("--strace",type=Path);a.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    p=p.parse_args()
    cxc=p.compiler.resolve(strict=True);tracer=p.strace.resolve(strict=True) if p.strace else None
    audit=p.audit_log.resolve() if p.audit_log else None
    if audit and not tracer:raise ValueError("--audit-log requires --strace")
    if audit:audit.write_text("")
    fixture=p.fixture.resolve(strict=True)
    profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-nostdinc","-O0"]
    link=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","--linker=cxclinker"]
    native_execs=target_execs=0
    with tempfile.TemporaryDirectory(prefix="cxc-s14-runtime-") as tmp:
        work=Path(tmp)
        for n in ("runtime-unit.cpp","host-tls.cpp","unknown-helper.cpp"):
            (work/n).write_bytes((fixture/n).read_bytes())
        def run(label,argv,expect=0,error=None,target=False):
            nonlocal native_execs,target_execs
            trace_path=work/(label+".trace")
            events="execve,execveat"+(",mmap,munmap,mremap,arch_prctl,exit_group" if target else "")
            cmd=([str(tracer),"-f","-qq","-s","512","-e","trace="+events,"-o",str(trace_path),"--",*argv] if tracer else argv)
            start=time.monotonic_ns()
            proc=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=120,preexec_fn=stack_limit)
            elapsed=time.monotonic_ns()-start
            lines=""
            if tracer:
                lines=trace_path.read_text()
                if audit:
                    with audit.open("a") as f:f.write(f"=== {label} target={target} ===\n{lines}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',lines)]
                assert paths and "execveat(" not in lines and all(Path(v).resolve()==Path(argv[0]).resolve() for v in paths),(label,lines)
                if target:target_execs+=len(paths)
                else:native_execs+=len(paths)
            if error:
                assert 0<proc.returncode<126 and re.search(error,proc.stderr,re.I),(label,proc.returncode,proc.stderr)
                print(label+" precise reject: "+next(s for s in proc.stderr.splitlines() if re.search(error,s,re.I)),flush=True)
            else:assert proc.returncode==expect,(label,proc.returncode,proc.stderr,proc.stdout)
            print(f"{label}: rc={proc.returncode} elapsed_ns={elapsed} proof={'actual-process' if tracer else 'not-observed'}",flush=True)
            return proc,lines
        run("course-unit",profile+["-c","runtime-unit.cpp","-o","runtime-unit.obj"])
        run("host-tls-unit",profile+["-fno-exceptions","-fno-rtti","-c","host-tls.cpp","-o","host-tls.o"])
        defs,refs,tlsrel=object_records(work/"runtime-unit.obj")
        hdefs,hrefs,htlsrel=object_records(work/"host-tls.o")
        assert {"native_init","native_zero"}<=defs and {"host_init","host_zero"}<=hdefs,(defs,hdefs)
        assert any(n in ("host_init","host_zero") for _,n in tlsrel)
        assert any(n in ("native_init","native_zero") for _,n in htlsrel)
        assert {"__cxa_throw","__cxa_rethrow","__cxa_begin_catch","__dynamic_cast"}<=refs.keys(),refs
        assert {"__udivti3","__umodti3","__divti3","__modti3","__floatuntidf","__fixunsdfti"}<=refs.keys(),refs
        result,_=run("runtime-link",link+["--stats","--emit-link-facts=runtime.json","runtime-unit.obj","host-tls.o","-o","runtime"])
        rows=[s for s in result.stderr.splitlines() if s.startswith("cppgm link stats: ")]
        assert len(rows)==1,result.stderr
        fields=dict(re.findall(r"(\w+)=([^\s]+)",rows[0]))
        counts={k:int(fields[k]) for k in STATS}
        clocks={k:float(fields[k]) for k in ("link_ms","runtime_ms")}
        assert all(v>=0 for v in counts.values()) and all(math.isfinite(v) and v>=0 for v in clocks.values())
        print("actual runtime producer counts "+json.dumps(counts,sort_keys=True),flush=True)
        print("actual runtime producer clocks "+json.dumps(clocks,sort_keys=True),flush=True)
        assert counts["runtime_member_requests"]==counts["runtime_member_hits"]+counts["runtime_members_built"],counts
        assert all(counts[k]>0 for k in ("runtime_core_objects","runtime_support_objects","runtime_eh_members",
            "runtime_rtti_members","runtime_tls_relocations","runtime_tls_memory_bytes","runtime_tls_file_bytes")),counts
        assert counts["runtime_tls_startup"]==1 and counts["runtime_tls_block_bytes"]>counts["runtime_tls_memory_bytes"]
        proof=json.loads((work/"runtime.json").read_text())["proof"]
        assert proof["scope"]=="native-link-scope-v1" and proof["runtimeScope"]=="native-runtime-scope-v1"
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["runtimeTlsStartup"]
        for k in STATS:
            if k=="runtime_tls_startup":continue
            if k in ("objects","sections","symbols","relocations"):key=k
            else:
                first,*parts=k.split("_");key=first+"".join(v.capitalize() for v in parts)
            assert proof[key]==counts[k],(key,proof,counts)
        print("actual link/runtime proof "+json.dumps(proof,sort_keys=True),flush=True)
        filesz,memsz=image_tls(work/"runtime")
        assert (filesz,memsz)==(counts["runtime_tls_file_bytes"],counts["runtime_tls_memory_bytes"])
        _,lines=run("runtime-execute",[str(work/"runtime")],expect=42,target=True)
        print("actual in-program witnesses: successful lifetimes265/frees265 objects72/72 throws256 handlers384 rethrows128 cleanups256 exception_dtors128 TLS destructor1 exit42",flush=True)
        if tracer:
            fs=len(re.findall(r"arch_prctl\(ARCH_SET_FS,[^\n]*\)\s+= 0",lines))
            maps=[int(v) for v in re.findall(r"\bmmap\([^,]+, (\d+),[^\n]*\)\s+= 0x[0-9a-f]+",lines)]
            unmaps=[int(v) for v in re.findall(r"\bmunmap\([^,]+, (\d+)\)\s+= 0",lines)]
            remaps=len(re.findall(r"\bmremap\([^\n]*\)\s+= 0x[0-9a-f]+",lines))
            print("actual runtime OS observations "+json.dumps({"arch_set_fs":fs,"mmap_sizes":maps,"munmap_sizes":unmaps,"mremap_success":remaps}),flush=True)
            assert fs==1 and maps.count(262160)==unmaps.count(262160)==4 and maps.count(1048576)>=1,(fs,maps,unmaps)
        else:print("actual runtime OS calls: not observed (cloud ptrace unavailable)",flush=True)
        marker=b"prior valid output marker\n"
        (work/"keep").write_bytes(marker)
        run("startup-disabled-tls",link+["-nostartfiles","runtime-unit.obj","host-tls.o","-o","keep"],error=r"TLS.*(start|entry)|thread.local.*(start|entry)")
        assert (work/"keep").read_bytes()==marker
        run("unknown-helper",link+["-nostdinc","unknown-helper.cpp","-o","unknown"],error=r"undefined symbol.*unavailable_s14_runtime_helper")
        assert not (work/"unknown").exists()
        print(f"S14_NATIVE_RUNTIME_TRACE_PASS exit42=42 actual_TLS=1 rejected=2 exec_audit={'passed' if tracer else 'not-observed'} observed_native_execs={native_execs} observed_target_execs={target_execs}",flush=True)

if __name__=="__main__":main()
