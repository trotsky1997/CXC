#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""S13 genuine Native archive extraction, internal ELF publication and actual work."""
import argparse
import json
import math
from pathlib import Path
import re
import resource
import struct
import subprocess
import tempfile
import time

ARCHIVES = 48
MEMBERS = 3
SELECTED = 2 * ARCHIVES
COUNTS = (
    "objects", "sections", "symbols", "relocations", "text_bytes", "rodata_bytes",
    "data_bytes", "bss_bytes", "archive_inputs", "archive_member_decodes",
    "archive_selected_members", "archive_prior_object_visits",
    "archive_prior_symbol_visits", "archive_selected_symbol_visits",
    "archive_wanted_visits", "archive_index_lookups", "archive_index_hits",
    "archive_synthetic_main_moves",
)
def cap_stack():
    old, hard = resource.getrlimit(resource.RLIMIT_STACK)
    soft = 8 * 1024 * 1024
    if old != resource.RLIM_INFINITY: soft = min(old, soft)
    resource.setrlimit(resource.RLIMIT_STACK, (soft, hard))

def check_executable(image):
    assert image[:6] == b"\x7fELF\x02\x01"
    etype, machine, version, entry, phoff, _, _, ehsize, entsize, num, *_ = struct.unpack_from("<HHIQQQIHHHHHH", image, 16)
    assert (etype,machine,version,ehsize,entsize)==(2,62,1,64,56)
    assert 0<num<=16 and phoff+num*entsize<=len(image)
    loads=[]
    for i in range(num):
        kind, flags, off, va, pa, file_size, mem_size, alignment = struct.unpack_from("<IIQQQQQQ", image, phoff+i*entsize)
        assert kind!=3, "no dynamic interpreter in static internal-link image"
        if kind==0x6474e551:
            assert flags&1==0,"non-executable stack"
        if kind!=1:continue
        assert flags&3!=3 and flags&4
        assert file_size<=mem_size and off+file_size<=len(image)
        assert alignment>0 and alignment&(alignment-1)==0 and off%alignment==va%alignment
        assert va==pa
        if loads:assert loads[-1][2]+loads[-1][4]<=va
        loads.append((flags,off,va,file_size,mem_size))
    assert any(flags&1 and va<=entry<va+file_size for flags,_,va,file_size,_ in loads)
    assert any(flags==6 and 0<file_size<mem_size for flags,_,_,file_size,mem_size in loads)
    info={"bytes":len(image),"entry":entry,"segments":loads}
    print("actual executable program headers "+json.dumps(info),flush=True)
    return info

def sources(work):
    names=[]
    def write(name,body):
        (work/(name+".cpp")).write_text(body)
        names.append(name)
    total=ARCHIVES*(ARCHIVES+1)//2
    write("main",'extern "C" int outer_0() noexcept;\n'+
        f'int main() {{ return outer_0()=={total} ? 42 : 1; }}\n')
    for i in range(ARCHIVES):
        # Real object declarations and loaded data; each function contributes
        # its distinct integer exactly once to the transitive result.
        write(f"outer{i}",f'extern "C" int inner_{i}() noexcept;\n'
            f'extern "C" int outer_{i}() noexcept {{ return inner_{i}(); }}\n')
        next_decl=(f'extern "C" int outer_{i+1}() noexcept;\n' if i+1<ARCHIVES else "")
        next_value=(f' + outer_{i+1}()' if i+1<ARCHIVES else "")
        write(f"inner{i}",next_decl+
            f'int value_{i}={i+1}; int zero_{i};\n'
            f'extern "C" int inner_{i}() noexcept {{ if(zero_{i}!=0)return -10000; '
            f'zero_{i}=value_{i}; return zero_{i}{next_value}; }}\n')
        write(f"unused{i}",f'extern "C" int never_needed_{i}() noexcept;\n'
            f'extern "C" int unused_{i}() noexcept {{ return never_needed_{i}(); }}\n')
    return names

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True,type=Path)
    parser.add_argument("--archive-unit",required=True,type=Path)
    parser.add_argument("--ar",required=True,type=Path)
    audit=parser.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace",type=Path)
    audit.add_argument("--without-process-audit",action="store_true")
    parser.add_argument("--audit-log",type=Path)
    args=parser.parse_args()
    cxc=args.compiler.resolve(strict=True)
    unit=args.archive_unit.resolve(strict=True)
    ar=args.ar.resolve(strict=True)
    tracer=args.strace.resolve(strict=True) if args.strace else None
    if args.audit_log and not tracer:parser.error("--audit-log requires --strace")
    alog=args.audit_log.resolve() if args.audit_log else None
    if alog:alog.write_text("")
    observed={"native":0,"unit":0,"ar":0,"execute":0}
    profile=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
             "-nostdinc","-fno-exceptions","-fno-rtti","-O0"]
    with tempfile.TemporaryDirectory(prefix="cxc-s13-link-") as tmp:
        work=Path(tmp)
        def run(label,argv,*,expect=0,error=None,role="native"):
            log=work/(label+".exec")
            cmd=([str(tracer),"-f","-qq","-s","512","-e","trace=execve,execveat","-o",str(log),"--",*argv] if tracer else argv)
            start=time.monotonic_ns()
            proc=subprocess.run(cmd,cwd=work,capture_output=True,text=True,timeout=120,preexec_fn=cap_stack)
            ns=time.monotonic_ns()-start
            n=0
            if tracer:
                events=log.read_text()
                if alog:
                    with alog.open("a") as f:f.write(f"=== {label} role={role} ===\n{events}\n")
                paths=[json.loads(v) for v in re.findall(r'execve\(("(?:[^"\\]|\\.)*"),',events)]
                assert paths and "execveat(" not in events and all(Path(v).resolve()==Path(argv[0]).resolve() for v in paths),(label,events)
                n=len(paths); observed[role]+=n
            if error:
                assert 0<proc.returncode<126 and re.search(error,proc.stderr),(label,proc.returncode,proc.stderr,proc.stdout)
                print(label+" precise reject: "+next(s for s in proc.stderr.splitlines() if re.search(error,s)),flush=True)
            else:assert proc.returncode==expect,(label,proc.returncode,proc.stderr,proc.stdout)
            assert ns>0
            # Count the actual ar invocations separately but don't emit 48 noisy lines.
            if role!="ar":print(f"{label}: rc={proc.returncode} elapsed_ns={ns} role={role} exec_audit={n if tracer else 'not-observed'}",flush=True)
            return proc,ns

        direct,_=run("archive-parser-unit",[str(unit)],role="unit")
        assert "S13_ARCHIVE_TRACE_UNIT_PASS members=2 index_entries=2 rejected_envelopes=3" in direct.stdout
        print(direct.stdout,end="",flush=True)
        names=sources(work)
        run("native-objects",profile+["-c",*[n+".cpp" for n in names]])
        for name in names:
            data=(work/(name+".o")).read_bytes()
            assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
        libs=[]; ar_ns=0
        for i in range(ARCHIVES):
            lib=f"lib{i}.a";libs.append(lib)
            _,ns=run(f"archive{i}",[str(ar),"rcs",lib,f"inner{i}.o",f"unused{i}.o",f"outer{i}.o"],role="ar")
            ar_ns+=ns
            assert (work/lib).read_bytes().startswith(b"!<arch>\n")
        print(f"prepared actual objects={len(names)} archives={len(libs)} ar_elapsed_ns={ar_ns}",flush=True)

        link=[str(cxc),"--backend=native","--linker=cxclinker","--target=linux","--compile-device=cpu"]
        result,_=run("ordered-link",link+["--stats","--emit-link-facts=link.json","main.o",*libs,"-o","good"])
        rows=[s for s in result.stderr.splitlines() if s.startswith("cppgm link stats: ")]
        assert len(rows)==1,result.stderr
        fields=dict(re.findall(r"(\w+)=([^\s]+)",rows[0]))
        counts={k:int(fields[k]) for k in COUNTS}
        timings={k:float(fields[k]) for k in ("link_ms","runtime_ms")}
        assert all(v>=0 for v in counts.values()) and all(math.isfinite(v) and v>=0 for v in timings.values())
        print("actual link producer counts "+json.dumps(counts,sort_keys=True),flush=True)
        print("actual link producer clocks "+json.dumps(timings,sort_keys=True),flush=True)
        assert counts["archive_inputs"]==ARCHIVES and counts["archive_member_decodes"]==ARCHIVES*MEMBERS
        assert counts["archive_selected_members"]==counts["archive_index_hits"]==SELECTED
        assert counts["archive_index_lookups"]>=SELECTED and counts["archive_wanted_visits"]>=counts["archive_index_lookups"]
        # Initial same workload really revisited 2,304 objects / 9,168 symbols.
        # A persistent prefix now collects the one direct main exactly once;
        # 96 other objects are still collected as actually selected members.
        assert counts["archive_prior_object_visits"]==1 and 0<counts["archive_prior_symbol_visits"]<=8,counts
        assert counts["archive_synthetic_main_moves"]<=counts["archive_selected_symbol_visits"],counts
        assert counts["archive_selected_symbol_visits"]>0 and counts["objects"]>=SELECTED+1
        assert counts["data_bytes"]>=4*ARCHIVES and counts["bss_bytes"]>=4*ARCHIVES
        assert counts["sections"]>0 and counts["symbols"]>=SELECTED and counts["relocations"]>=SELECTED

        image=check_executable((work/"good").read_bytes())
        proof=json.loads((work/"link.json").read_text())["proof"]
        print("actual link proof "+json.dumps(proof,sort_keys=True),flush=True)
        assert proof["scope"]=="native-link-scope-v1" and proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
        assert proof["archiveInputs"]==ARCHIVES and proof["archiveMembersDecoded"]==ARCHIVES*MEMBERS and proof["archiveMembersSelected"]==SELECTED
        for name in ("objects","sections","symbols","relocations"):assert proof[name]==counts[name],proof
        for name in ("inputSectionsChecked","inputSymbolsChecked","inputRelocationsChecked"):assert proof[name]>0,proof
        assert proof["entryAddress"]==image["entry"] and proof["executableBytes"]==image["bytes"]
        run("ordered-execute",[str(work/"good")],expect=42,role="execute")
        # Targeted incremental-state regressions: exercise the synthetic
        # entry reference in an actual archive, then direct objects added
        # after an already-completed archive. Reuse identical CXC objects.
        run("archive-main-pack",[str(ar),"rcs","libmain.a","main.o","unused0.o"],role="ar")
        main_archive,_=run("archive-main-link",link+["--stats","--emit-link-facts=archive-main.json",
            "libmain.a",*libs,"-o","archive-main"])
        main_proof=json.loads((work/"archive-main.json").read_text())["proof"]
        assert main_proof["validatedInputs"] and main_proof["validatedImage"]
        assert main_proof["archiveInputs"]==ARCHIVES+1 and main_proof["archiveMembersSelected"]==SELECTED+1
        main_counts=dict(re.findall(r"(\w+)=([^\s]+)",next(s for s in main_archive.stderr.splitlines() if s.startswith("cppgm link stats: "))))
        assert int(main_counts["archive_prior_object_visits"])==0 and int(main_counts["archive_synthetic_main_moves"])>0,main_counts
        print("actual archive-main maintenance "+json.dumps({k:int(main_counts[k]) for k in COUNTS},sort_keys=True),flush=True)
        run("archive-main-execute",[str(work/"archive-main")],expect=42,role="execute")
        direct,_=run("interleave-link",link+["--stats","--emit-link-facts=interleave.json",
            "main.o",libs[0],"outer1.o","inner1.o",*libs[2:],"-o","interleave"])
        direct_proof=json.loads((work/"interleave.json").read_text())["proof"]
        assert direct_proof["validatedInputs"] and direct_proof["validatedImage"]
        assert direct_proof["archiveInputs"]==ARCHIVES-1 and direct_proof["archiveMembersSelected"]==SELECTED-2
        direct_counts=dict(re.findall(r"(\w+)=([^\s]+)",next(s for s in direct.stderr.splitlines() if s.startswith("cppgm link stats: "))))
        assert int(direct_counts["archive_prior_object_visits"])==3,direct_counts
        print("actual interleave maintenance "+json.dumps({k:int(direct_counts[k]) for k in COUNTS},sort_keys=True),flush=True)
        run("interleave-execute",[str(work/"interleave")],expect=42,role="execute")
        # Failed link must preserve pre-existing primary and secondary output.
        marker=b"prior executable sentinel\n";facts=b"prior facts sentinel\n"
        (work/"keep").write_bytes(marker);(work/"keep.json").write_bytes(facts)
        run("bad-order",link+["--emit-link-facts=keep.json","main.o",*reversed(libs),"-o","keep"],
            error=r"undefined symbol.*outer_1\b")
        assert (work/"keep").read_bytes()==marker and (work/"keep.json").read_bytes()==facts
        run("missing",link+["main.o","-o","missing"],error=r"undefined symbol.*outer_0\b")
        assert not (work/"missing").exists()
        run("duplicate",link+["main.o","outer0.o","outer0.o",*libs,"-o","duplicate"],
            error=r"duplicate symbol: outer_0\b")
        assert not (work/"duplicate").exists()
        (work/"truncated.a").write_bytes((work/libs[0]).read_bytes()[:20])
        run("truncated-archive",link+["main.o","truncated.a","-o","truncated"],error=r"truncated\.a: malformed archive")
        assert not (work/"truncated").exists()
        print(f"S13_NATIVE_LINKER_TRACE_PASS objects={len(names)} archives={ARCHIVES} selected={SELECTED} runtime42=42 archive_main42=42 interleave42=42 rejected=4 "
              f"exec_audit={'passed' if tracer else 'not-observed'} observed_execs={json.dumps(observed,sort_keys=True)}",flush=True)

if __name__=="__main__":main()
