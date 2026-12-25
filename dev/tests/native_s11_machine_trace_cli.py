#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S11 actual x86-64 Native machine encoding, ELF reader boundaries and execution."""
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

FUNCTIONS=128
LONG_CALLS=128
STACK_BYTES=8*1024*1024

def cap_stack():
    _,hard=resource.getrlimit(resource.RLIMIT_STACK)
    if hard!=resource.RLIM_INFINITY and hard<STACK_BYTES:
        raise RuntimeError("hard stack limit below 8 MiB")
    resource.setrlimit(resource.RLIMIT_STACK,(STACK_BYTES,hard))

def source():
    # Ordinary unsigned scalar operations have defined wraparound; no
    # exceptions, RTTI or external runtime helper is needed.
    lines=['extern "C" { unsigned bias=3; unsigned sink; }',
           'extern "C" __attribute__((noinline)) unsigned leaf(unsigned n) noexcept { sink=n; return n+bias; }']
    lines += [f'extern "C" __attribute__((noinline)) unsigned probe{i}(unsigned n) noexcept '
              f'{{ if(n=={i}u) return leaf(14u); return leaf(22u); }}' for i in range(FUNCTIONS)]
    lines += ['extern "C" __attribute__((noinline)) unsigned long_path(bool flag) noexcept {',
              '  unsigned v=0; if(flag){']
    lines += [f'    v+=leaf({i}u);' for i in range(LONG_CALLS)]
    lines += ['  } return v;', '}',
              'extern "C" __attribute__((noinline)) unsigned looped(unsigned count) noexcept {',
              '  unsigned sum=0; for(unsigned i=0;i<count;++i) sum+=leaf(i); return sum;',
              '}','int main(){']
    lines += [f'  if(probe{i}({i}u)!=17u || probe{i}({i+1}u)!=25u) return 1;'
              for i in range(FUNCTIONS)]
    lines += ['  if(long_path(false)!=0u || long_path(true)!=8512u) return 2;',
              '  if(looped(2u)!=7u || sink!=1u) return 3;',
              '  return 42;', '}']
    return "\n".join(lines)+"\n"

def elf_census(data):
    assert data[:6]==b"\x7fELF\x02\x01" and len(data)>=64
    assert struct.unpack_from("<HH",data,16)==(1,62)
    table=struct.unpack_from("<Q",data,40)[0]
    stride,count,names=struct.unpack_from("<HHH",data,58)
    assert stride==64 and 0<count<0xff00 and 0<names<count
    assert table<=len(data) and count*stride<=len(data)-table
    headers=[struct.unpack_from("<IIQQQQIIQQ",data,table+i*stride) for i in range(count)]
    def contents(h):
        off,size=h[4:6]
        assert off<=len(data) and size<=len(data)-off
        return data[off:off+size]
    def string(table,off):
        assert 0<=off<len(table)
        stop=table.index(0,off)
        return table[off:stop].decode("ascii")
    shstr=contents(headers[names])
    sections={i:string(shstr,h[0]) for i,h in enumerate(headers)}
    for i,h in enumerate(headers):
        if i and h[1]!=8: contents(h)
        assert h[8]==0 or not h[8]&(h[8]-1),(sections[i],h[8])
    symtab=[(i,h) for i,h in enumerate(headers) if h[1]==2]
    assert len(symtab)==1
    table_index,sym=symtab[0]
    assert sym[9]==24 and sym[5]%24==0 and 0<sym[6]<count and headers[sym[6]][1]==3
    strings=contents(headers[sym[6]])
    symbols=[]
    for at in range(sym[4],sym[4]+sym[5],24):
        name,info,other,index,value,size=struct.unpack_from("<IBBHQQ",data,at)
        symbols.append((string(strings,name),info&15,index,value,size))
    seen={}
    for name,kind,index,value,size in symbols:
        if kind==2 and index:
            assert index<count and headers[index][2]&4 and 0<size<=headers[index][5]-value,(name,index,value,size)
            assert name not in seen,name
            seen[name]=(index,value,size)
        if name in ("bias","sink"):
            assert kind==1 and index<count and size==4
            assert sections[index]==(".data" if name=="bias" else ".bss"),(name,sections[index])
    expected={f"probe{i}" for i in range(FUNCTIONS)}|{"leaf","long_path","looped","main"}
    assert expected<=set(seen),expected-set(seen)
    relocs=0;reloc_types=Counter();targets=Counter()
    for h in headers:
        if h[1]!=4:continue
        assert h[6]==table_index and 0<h[7]<count and h[9]==24 and h[5]%24==0
        target=headers[h[7]]
        for at in range(h[4],h[4]+h[5],24):
            offset,info,addend=struct.unpack_from("<QQq",data,at)
            symbol,kind=info>>32,info&0xffffffff
            assert symbol<len(symbols) and offset<=target[5],(symbol,offset,target)
            # For the ordinary common x86-64 emitted relocations, check
            # actual displacement storage, not just the start offset.
            width={1:8,2:4,4:4,9:4,10:4,11:4,41:4,42:4}.get(kind)
            if width is not None:assert width<=target[5]-offset,(offset,width,target[5])
            relocs+=1;reloc_types[kind]+=1
            if target[2]&4:targets[symbols[symbol][0]]+=1
    textbytes=sum(h[5] for h in headers if (h[2]&6)==6)
    assert textbytes>0 and relocs>FUNCTIONS and targets["leaf"]>0 and targets["bias"]>0 and targets["sink"]>0,targets
    print("ELF census "+json.dumps({"bytes":len(data),"sections":count,"symbols":len(symbols),
                                     "functions":len(seen),"text_bytes":textbytes,
                                     "relocations":relocs,"relocation_types":dict(reloc_types),
                                     "leaf_relocations":targets["leaf"],"bias_relocations":targets["bias"],
                                     "sink_relocations":targets["sink"]},sort_keys=True),flush=True)
    return table,textbytes,relocs,len(seen)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--reader-unit",required=True,type=Path)
    p.add_argument("--objdump",required=True,type=Path)
    audit=p.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path)
    audit.add_argument("--without-process-audit",action="store_true")
    p.add_argument("--audit-log",type=Path)
    a=p.parse_args()
    cxc=a.compiler.resolve(strict=True);reader=a.reader_unit.resolve(strict=True);objdump=a.objdump.resolve(strict=True)
    tracer=a.strace.resolve(strict=True) if a.strace else None
    if a.audit_log and not tracer:p.error("--audit-log requires --strace")
    alog=a.audit_log.resolve() if a.audit_log else None
    if alog:alog.write_text("")
    profile=[str(cxc),"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","-nostdinc",
             "-fno-exceptions","-fno-rtti","-O1"]
    observed=0
    with tempfile.TemporaryDirectory(prefix="cxc-s11-machine-") as tmp:
        work=Path(tmp)
        def run(label,argv,expect=0,error=None):
            nonlocal observed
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
                    with alog.open("a") as f:f.write(f"=== {label} ===\n{audit_text}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:(?:[^"\\])|\\.)*"),',audit_text)]
                assert paths and all(Path(path).resolve()==Path(argv[0]).resolve() for path in paths),(label,audit_text)
                assert "execveat(" not in audit_text,(label,audit_text)
                observed+=len(paths)
            if error:
                assert 0<proc.returncode<126 and re.search(error,proc.stderr),(label,proc.returncode,proc.stderr)
                print(f"{label}: observed diagnostic: "+next(s for s in proc.stderr.splitlines() if re.search(error,s)),flush=True)
            else:assert proc.returncode==expect,(label,proc.returncode,proc.stderr,proc.stdout)
            assert elapsed>0
            print(f"{label}: rc={proc.returncode} elapsed_ns={elapsed} exec_audit={len(paths) if tracer else 'not-observed'}",flush=True)
            return proc
        (work/"machine.cpp").write_text(source())
        compiled=run("machine-compile",profile+["--stats","-c","machine.cpp","-o","machine.o"])
        rows=[r for r in compiled.stderr.splitlines() if r.startswith("cppgm compile stats ")]
        assert len(rows)==1,compiled.stderr
        values=dict(re.findall(r"(\w+)=([^\s]+)",rows[0]))
        metrics={k:int(values[k]) for k in ("functions","retained_functions","lowir_instructions","mir_instructions",
                 "code_bytes","sections","symbols","relocations","encode_passes","encode_mir_visits",
                 "relax_sweeps","relax_checks","relax_offset_queries","relax_prefix_steps","short_branches","long_branches",
                 "code_fixups","section_bytes","peak_rss_kb")}
        times={k:float(values[k]) for k in ("front_ms","lower_and_object_ms","select_ms","encode_ms")}
        assert all(v>=0 for v in metrics.values()) and all(math.isfinite(v) and v>=0 for v in times.values()),metrics
        print("actual machine producer counters "+json.dumps(metrics,sort_keys=True),flush=True)
        print("actual machine producer phases "+json.dumps(times,sort_keys=True),flush=True)
        assert metrics["retained_functions"]>=FUNCTIONS+4 and metrics["functions"]>=FUNCTIONS+4,metrics
        assert metrics["code_bytes"]>0 and metrics["encode_passes"]>0 and metrics["encode_mir_visits"]>0,metrics
        assert metrics["relax_sweeps"]>0 and metrics["relax_checks"]>0 and metrics["short_branches"]>0 and metrics["long_branches"]>0,metrics
        data=(work/"machine.o").read_bytes()
        table,textbytes,relocs,functions=elf_census(data)
        assert textbytes>=metrics["code_bytes"] and relocs>=metrics["code_fixups"],(textbytes,relocs,metrics)
        # Independent decoded instruction encodings, not scanning arbitrary
        # immediates for byte patterns. GNU objdump receives only good ELF.
        dis=run("machine-disassembly",[str(objdump),"-d","-w","machine.o"])
        short=near=calls=returns=0
        for line in dis.stdout.splitlines():
            m=re.match(r"^\s*[0-9a-f]+:\s+((?:[0-9a-f]{2}\s+)+)\s*([a-z][a-z0-9]*)\b",line)
            if not m:continue
            b=bytes.fromhex(m.group(1));op=m.group(2)
            if op.startswith("j"):
                short+=bool((len(b)==2) and (b[0]==0xeb or 0x70<=b[0]<=0x7f))
                near+=bool((len(b)==5 and b[0]==0xe9) or (len(b)==6 and b[0]==0x0f and 0x80<=b[1]<=0x8f))
            if op.startswith("call") and len(b)==5 and b[0]==0xe8:calls+=1
            if op.startswith("ret"):returns+=1
        assert short>0 and near>0 and calls>0 and returns>0,(short,near,calls,returns)
        print(f"actual instruction decode rel8_branches={short} rel32_branches={near} direct_calls={calls} returns={returns}",flush=True)
        decoded=run("actual-elf-reader-unit",[str(reader),str(work/"machine.o")])
        assert "S11_ELF_READER_TRACE_UNIT_PASS" in decoded.stdout,decoded.stdout
        print(decoded.stdout,end="",flush=True)
        # Existing native linker is only a consumer/real execution oracle for
        # the machine product, not a claim of new linker functionality.
        run("internal-link",[str(cxc),"--backend=native","--linker=cxclinker","machine.o","-o","machine"])
        assert (work/"machine").read_bytes()[:6]==b"\x7fELF\x02\x01"
        run("native-execute",[str(work/"machine")],expect=42)
        # Independently exercise actual public reader transaction with a
        # private malformed table image; never execute invalid bytes.
        corrupted=bytearray(data)
        struct.pack_into("<Q",corrupted,40,len(data)+1)
        (work/"invalid.o").write_bytes(corrupted)
        marker=b"existing user output\n"
        (work/"retain").write_bytes(marker)
        run("public-reader-reject",[str(cxc),"--backend=native","--linker=cxclinker","invalid.o","-o","retain"],
            error=r"invalid\.o:.*malformed section header table")
        assert (work/"retain").read_bytes()==marker
        print(f"S11_NATIVE_MACHINE_TRACE_PASS functions={functions} branches_rel8={short} branches_rel32={near} "
              f"actual_relocations={relocs} runtime=42 reader_negative_buffers=7 "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_execs={observed}",flush=True)

if __name__=="__main__":
    main()

