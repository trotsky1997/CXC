#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Physical actual generated Linux mapped allocation, one-thread only."""
import argparse,json,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
src=Path(__file__).resolve().parent/"fixtures/native_mapped_allocation"
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"-O0","-nostdinc","-nostdinc++"]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==expected,(name,r.returncode,r.stderr)
def actual(label,exit_code,expected_maps,expected_unmaps,expected_remaps):
    obj=d/(label+".obj");dep=d/(label+".dependencies.json");diag=d/(label+".diagnostics.json")
    run(label+"-compile",[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src/(label+".cpp"),"-o",obj])
    fact=json.loads(dep.read_text());assert fact["accepted"] and fact["complete"] and fact["objectBytes"]==obj.stat().st_size
    seen[label+"-compile"]["objectBytes"]=obj.stat().st_size;save()
    exe=d/(label+".app");link=d/(label+".link.json")
    run(label+"-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["runtimeMappedAllocation"] is True
    assert proof["archiveMembersSelected"]==0
    seen[label+"-link"]["proof"]=proof;save()
    trace=d/(label+".trace")
    run(label+"-target",["strace","-qq","-e","trace=mmap,mremap,munmap,arch_prctl","-o",trace,exe],exit_code)
    maps=[];unmaps=[];remaps=[];owned={}
    for line in trace.read_text().splitlines():
        m=re.search(r"mmap\(NULL, (\d+), .*\)\s+= (0x[0-9a-f]+)$",line)
        if m:
            size=int(m[1]);address=int(m[2],16);assert address not in owned
            maps.append(size);owned[address]=size;continue
        m=re.search(r"mremap\((0x[0-9a-f]+), (\d+), (\d+), MREMAP_MAYMOVE\)\s+= (0x[0-9a-f]+)$",line)
        if m:
            old,oldsize,newsize,newaddr=int(m[1],16),int(m[2]),int(m[3]),int(m[4],16)
            assert owned.pop(old)==oldsize and newaddr not in owned
            owned[newaddr]=newsize;remaps.append([oldsize,newsize]);continue
        m=re.search(r"munmap\((0x[0-9a-f]+), (\d+)\)\s+= 0$",line)
        if m:
            address,size=int(m[1],16),int(m[2]);assert owned.pop(address)==size
            unmaps.append(size);continue
        assert line.startswith("arch_prctl("),line
    seen[label+"-target"].update(maps=maps,unmaps=unmaps,remaps=remaps,remainingOwners=owned);save()
    assert maps==expected_maps and unmaps==expected_unmaps and remaps==expected_remaps,(label,maps,unmaps,remaps,owned)
    if exit_code==42: assert not owned
    elif label=="header_fault": assert list(owned.values())==[32]
    else: assert not owned
actual("main",42,[32,48,48,32,96,48],[8224,48,32,32,96,48],[[48,8224]])
actual("oversized_exception",134,[],[],[])
actual("header_fault",134,[32],[],[])
print("S40 actual isolated Linux mapped allocation/ownership/exception boundary PASS; no worker")
