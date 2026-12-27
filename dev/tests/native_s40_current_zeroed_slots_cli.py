#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused actual fixed-count Native hash-slot owner; never whole source admission."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
src=root/"dev/tests/fixtures/native_zeroed_slots/main.cpp";assert src.stat().st_size==5153
owner=root/"dev/src/support/memory/zeroed_slots.h";assert owner.stat().st_size==3537
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
report={"scope":"ordinary-native-fixed-zeroed-hash-slot-owner","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "actions":{},"strictClaim":False,"wholeSemanticTablesVerified":False}
def save():(out/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
def action(name,argv,trace=None,env=None):
    command=["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+trace,"-o",str(out/(name+".trace")),*argv] if trace else argv
    start=time.monotonic_ns();q=subprocess.run(command,cwd=out,env=env,capture_output=True,timeout=120)
    report["actions"][name]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start,
        "stdoutBytes":len(q.stdout),"stderrBytes":len(q.stderr)}
    (out/(name+".stdout")).write_bytes(q.stdout);(out/(name+".stderr")).write_bytes(q.stderr);save()
    return q
def owners(data):
    rows=[tuple(map(int,x)) for x in re.findall(rb"^owner ([0-9]+) ([0-9]+)$",data,re.M)]
    assert len(rows)==6 and [n for _,n in rows]==[16384,32768,8192,4096,8192,12288]
    assert all(ptr>0 for ptr,_ in rows)
    return rows
# This host execution tests only the same fixture's C++ lifetime/owner
# semantics; it is not an ordinary Native product dependency.
host=out/"host-unit"
q=action("host-compile",["/usr/bin/g++","-std=c++23","-O0","-I"+str(root/"dev/src"),str(src),"-o",str(host)])
if q.returncode:print(q.stderr.decode(errors="replace"));raise SystemExit(1)
report["actions"]["host-compile"]["imageBytes"]=host.stat().st_size;save()
q=action("host-target",[str(host)])
assert q.returncode==42 and not q.stderr;owners(q.stdout)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
      "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
trace="execve,execveat,connect"
q=action("compile",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),
    "-c",str(src),"-o",str(obj)],trace,env)
def only_native(name):
    tr=(out/(name+".trace")).read_text()
    assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
only_native("compile")
if q.returncode:
    assert not obj.exists();print(q.stderr.decode(errors="replace"));raise SystemExit(1)
t,d,g=(json.loads(x.read_text()) for x in (typed,deps,diag))
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
actual=set()
for row in d["inputs"]:
    p=Path(row["path"]);s=p.stat();assert (s.st_dev,s.st_ino,s.st_size)==(row["device"],row["inode"],row["bytes"]);actual.add(p.resolve(strict=True))
assert src in actual and owner in actual and all(x.is_relative_to(root) or x.is_relative_to(sdk/"sysroot") for x in actual)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+main$",raw,re.M)
imports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)))
assert {"calloc","free"}<=set(imports)
report["actions"]["compile"].update(objectBytes=obj.stat().st_size,namedPhysicalImports=imports,inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"]);save()
image=out/"fixture";proof_path=out/"link.json"
q=action("link",[*base,"--linker=cxclinker","--link-facts",str(proof_path),str(obj),"-o",str(image)],trace,env);only_native("link")
assert q.returncode==0
proof=json.loads(proof_path.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
report["imageBytes"]=image.stat().st_size;save()
q=action("target",[str(image)],"mmap,munmap,brk",env)
assert q.returncode==42 and not q.stderr
rows=owners(q.stdout)
# Map each genuine fixture-emitted owned pointer and logical extent to an
# actual successful anonymous mapping and its later exact release.
lines=(out/"target.trace").read_text().splitlines()
maps=[];unmaps=[]
for i,line in enumerate(lines):
    m=re.search(r"mmap\(NULL,\s*(\d+),.*MAP_ANONYMOUS.*\)\s*=\s*(0x[0-9a-f]+)",line)
    if m:maps.append((i,int(m[2],16),int(m[1])))
    m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s*=\s*0\b",line)
    if m:unmaps.append((i,int(m[1],16),int(m[2])))
pairs=[];used_maps=set();used_unmaps=set()
for ptr,n in rows:
    candidates=[]
    for i,start,length in maps:
        if i in used_maps or not(start<=ptr and ptr+n<=start+length):continue
        for j,baseaddr,extent in unmaps:
            if j>i and j not in used_unmaps and start==baseaddr and length==extent:
                candidates.append((i,j,start,length));break
    assert candidates,(ptr,n)
    i,j,start,length=candidates[0];used_maps.add(i);used_unmaps.add(j)
    pairs.append(dict(pointer=ptr,logicalBytes=n,mapBase=start,mapBytes=length,mapLine=i+1,releaseLine=j+1))
report.update(ownerPairs=pairs,ownerLogicalBytes=sum(n for _,n in rows),physicalMappingCount=len(maps),physicalReleaseCount=len(unmaps),fixtureObserved=True)
save();print(json.dumps(report))
