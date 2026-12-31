#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual lease tokens/process seal and finalization; no worker execution."""
import argparse,json,re,subprocess,time
from pathlib import Path
from native_elf_text_observer import executable_text
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--resume-main",type=Path)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;repo=dev.parent;src=dev/"tests/fixtures/native_worker_lease_lifecycle"
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"-O0","-nostdinc","-nostdinc++","-I",repo/"sdk/runtime/include"]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==expected,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors="replace")
for label,expected in (("main",42),("duplicate_release",134),("underflow",134),("unowned",134),("active_exit",134),("unsealed_drain",134)):
    if label=="main" and a.resume_main:
        prior=a.resume_main.resolve(strict=True)
        previous=json.loads((prior/"observations.json").read_text())
        assert previous["main-compile"]["rc"]==0 and previous["main-link"]["rc"]==0 and "main-target" not in previous
        exe=prior/"main.app";obj=prior/"main.obj";link=prior/"main.link.json"
        proof=json.loads(link.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["runtimeWorkerLease"] and proof["runtimeMappedAllocation"]
        assert Path(proof["sdkRoot"]).resolve()==root and previous["main-compile"]["argv"][0]==str(root/"bin/cxc")
        assert (src/"main.cpp").as_posix() in previous["main-compile"]["argv"]
        assert previous["main-compile"]["objectBytes"]==obj.stat().st_size and proof["executableBytes"]==exe.stat().st_size
        seen["main-retained"]={"sourceReceipt":str(prior),"objectBytes":obj.stat().st_size,"proof":proof};save()
    else:
        obj=d/(label+".obj");dep=d/(label+".dependencies.json");diag=d/(label+".diagnostics.json")
        run(label+"-compile",[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src/(label+".cpp"),"-o",obj])
        fact=json.loads(dep.read_text());assert fact["accepted"] and fact["complete"] and fact["objectBytes"]==obj.stat().st_size
        seen[label+"-compile"]["objectBytes"]=obj.stat().st_size;save()
        exe=d/(label+".app");link=d/(label+".link.json")
        run(label+"-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
        proof=json.loads(link.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["runtimeWorkerLease"] and proof["runtimeMappedAllocation"]
        seen[label+"-link"]["proof"]=proof;save()
    if label=="main":
        raw,address,extent=executable_text(exe,proof,d,label)
        physical=run("main-physical",["objdump","-D","-b","binary","-m","i386:x86-64","--adjust-vma="+hex(address),raw])
        seen["main-physical"]["physicalText"]=extent;save()
        assert len(re.findall(r"lock\s+cmpxchg",physical))>=6
    trace=d/(label+".trace")
    run(label+"-target",["strace","-qq","-e","trace=mmap,munmap,arch_prctl","-o",trace,exe],expected)
    owned={};maps=[];released=[]
    for line in trace.read_text().splitlines():
        m=re.search(r"mmap\(NULL, (\d+), .*\)\s+= (0x[0-9a-f]+)$",line)
        if m:
            size,address=int(m[1]),int(m[2],16);assert address not in owned
            owned[address]=size;maps.append(size);continue
        m=re.search(r"munmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",line)
        if m:
            address,size=int(m[1],16),int(m[2]);assert owned.pop(address)==size
            released.append(size);continue
        assert line.startswith("arch_prctl("),line
    if label=="main":assert maps==released==[48]*4 and not owned,(maps,released,owned)
    elif label in ("active_exit","unsealed_drain"):assert maps==[48] and not released and list(owned.values())==[48]
    else:assert not maps and not released
    seen[label+"-target"].update(maps=maps,released=released,remainingOwners=owned);save()
print("S40 actual stable lease/single process seal and owned LIFO nodes PASS; no worker execution")
