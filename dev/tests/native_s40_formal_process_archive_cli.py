#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact actual formal process archive export/env/reloc controls, isolated SDK copy."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_selected_process_memory_archive_cli import member,elf_sections

def tables(data):
    start,sections_offset,sections=elf_sections(data,b"process.obj")
    sym,=[x for x in sections if x[1]==2];strings=sections[sym[6]]
    names={}
    for n in range(sym[5]//sym[9]):
        at=start+sym[4]+n*sym[9]
        name,info,other,section,value,size=struct.unpack_from("<IBBHQQ",data,at)
        off=start+strings[4]+name;end=data.index(b"\0",off,start+strings[4]+strings[5])
        names[data[off:end]]=(n,off,section,value,size)
    return start,sections,names
def wrong_name(data,name):
    _,_,names=tables(data);at=names[name][1];changed=bytearray(data)
    changed[at+1]=ord("X");return changed
def wrong_literal(data):
    start,sections,names=tables(data);_,_,idx,at,size=names[b"@__strlit__21"]
    assert at==0x134 and size==9
    absolute=start+sections[idx][4]+at;assert data[absolute:absolute+size]==b"LC_ALL=C\0"
    changed=bytearray(data);changed[absolute]=ord("X");return changed
def wrong_null_env(data):
    start,sections,names=tables(data);_,_,idx,at,size=names[b"@__constexpr_template__3"]
    assert at==0x148 and size==24
    absolute=start+sections[idx][4]+at;assert data[absolute:absolute+size]==bytes(24)
    changed=bytearray(data);changed[absolute+16]=1;return changed
def wrong_relocation(data,env,target):
    start,sections,names=tables(data)
    if env:
        old=names[b"@__strlit__21"][0];new=names[b"@__strlit__22"][0]
        section=2;offset=0x148;kind=1;addend=0
    else:
        old=names[b"_ZN12_GLOBAL__N_115valid_argumentsEPKPKcPKmm"][0]
        new=names[b"_ZN12_GLOBAL__N_117valid_environmentEPKPKcm"][0]
        section=1;offset=0x1b8;kind=4;addend=-4
    found=[]
    for sec in sections:
        if sec[1]==4 and sec[7]==section:
            for i in range(sec[5]//sec[9]):
                row=start+sec[4]+i*sec[9];at,info,actual=struct.unpack_from("<QQq",data,row)
                if at==offset:
                    assert info==(old<<32|kind) and actual==addend
                    found.append(row)
    (row,)=found;changed=bytearray(data)
    if target:struct.pack_into("<Q",changed,row+8,new<<32|kind)
    else:struct.pack_into("<q",changed,row+16,addend+1)
    return changed

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True);a=p.parse_args()
    sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-process/libcxrt-process.a"
    assert archive.is_file() and not archive.is_symlink();original=archive.read_bytes()
    assert member(original,b"process.obj")[1]==17952
    events=[];start=time.monotonic_ns()
    def inspect(label,root,selected,expected,msg=""):
        exe=root/"bin/cxc";argv=[exe,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run(["strace","-f","-e","trace=execve,openat","-s","8192","-o",str(trace),*map(str,argv)],
                         capture_output=True,timeout=60,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"})
        events.append({"label":label,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(exe)]
        assert q.returncode==expected,(label,q.returncode,q.stderr)
        if expected:
            assert not q.stdout.strip() and "native freestanding process archive:" in q.stderr.decode() and msg in q.stderr.decode(),(label,q.stderr)
            assert "libcxrt-process.a" in tr
        else:
            j=json.loads(q.stdout);assert j["accepted"]
            if selected:
                c=j["components"]["freestanding-process"]
                assert c["archiveMembers"]==1 and c["archiveBytes"]==len(original) and j["work"]["processHeaderFiles"]==2
            else:
                assert j["selectedComponents"]==["core"] and "libcxrt-process.a" not in tr
                assert all(j["work"]["process"+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
    run=b"_ZN2cx6native19run_formal_compilerEPKPKcPKmmRNS0_29FormalCompilerOutputDirectoryENS0_21FormalCompilerCaptureERiRNS0_25FormalCompilerLaunchStageE"
    interpreter=b"_ZN2cx6native25run_interpreter_componentEPKPKcPKmmS4_mRiRNS0_20ComponentLaunchStageE"
    with tempfile.TemporaryDirectory(prefix=".formal-process-archive-control-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link)
        copy=clone/archive.relative_to(sdk);copy.unlink()
        cases=[
            ("wrong-formal-export",lambda:wrong_name(original,run),"unexpected process symbol"),
            ("wrong-interpreter-export",lambda:wrong_name(original,interpreter),"unexpected process symbol"),
            ("wrong-environment-literal",lambda:wrong_literal(original),"unexpected process readonly bytes"),
            ("wrong-environment-null",lambda:wrong_null_env(original),"unexpected process readonly bytes"),
            ("wrong-environment-relocation-target",lambda:wrong_relocation(original,True,True),"unexpected process exact relocation"),
            ("wrong-environment-relocation-addend",lambda:wrong_relocation(original,True,False),"unexpected process exact relocation"),
            ("wrong-text-relocation-target",lambda:wrong_relocation(original,False,True),"unexpected process exact relocation")]
        for n,(label,change,msg) in enumerate(cases):
            copy.write_bytes(change())
            if n==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copy.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","archiveBytes":len(original),"actions":events,"elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
