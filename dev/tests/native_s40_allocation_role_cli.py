#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual single selected allocation declaration role and reserve ownership."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--directory",type=Path,required=True)
p.add_argument("--installed",action="store_true")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=Path(__file__).resolve().parents[2];out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
src=root/"dev/tests/fixtures/native_allocation_role/main.cpp"
source_headers=root/"sdk/runtime/include/cx"
selected=sdk/"sysroot/usr/lib/cxc"
names=("native_allocation_api.hpp","freestanding_cstdlib.hpp","owned_char_storage.hpp")
overlay=None
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0"]
if a.installed:
    actual={name:(selected/("freestanding-string" if name=="owned_char_storage.hpp" else "freestanding-cstdlib")/"include/cx"/name).resolve(strict=True) for name in names}
    assert all(actual[x].read_bytes()==(source_headers/x).read_bytes() for x in names)
else:
    overlay=out/"source-headers";(overlay/"cx").mkdir(parents=True)
    actual={name:overlay/"cx"/name for name in names}
    for name,path in actual.items():shutil.copy2(source_headers/name,path)
    # Broad cstdlib retains its genuine quoted sibling float_parse.hpp.
    # A source-only overlay does not copy unchanged SDK headers; expose
    # precisely the matching selected cstdlib sibling directory so the
    # actual installed physical dependency is retained.
    base+=["-I",overlay,"-I",selected/"freestanding-cstdlib/include/cx"]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
actions={};start=time.monotonic_ns()
def run(label,argv,rc=0,events="execve,execveat,connect"):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");before=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,"-o",str(trace),*argv],
                     cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
    (out/(label+".exit")).write_text(str(r.returncode));raw=trace.read_text()
    actions[label]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-before}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert r.returncode==rc,(label,r.stderr)
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    return r,raw
obj=out/"witness.obj";typed=out/"typed.json";deps=out/"deps.json"
run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj])
t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for row in d["inputs"]:
    q=Path(row["path"]);st=q.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(q.resolve(strict=True))
expected={q.resolve(strict=True) for q in actual.values()}
float_parse=(selected/"freestanding-cstdlib/include/cx/float_parse.hpp").resolve(strict=True)
assert expected|{src.resolve(strict=True),float_parse}<=physical
assert all(q==src.resolve(strict=True) or q.is_relative_to(sdk/"sysroot") or
           (overlay and q.is_relative_to(overlay)) for q in physical)
assert not (physical&{q.resolve(strict=True) for q in (
    selected/"freestanding-cstdlib/include/cx/freestanding_cstdlib.hpp",
    selected/"freestanding-string/include/cx/owned_char_storage.hpp")} - expected)
role=actual["native_allocation_api.hpp"].resolve(strict=True)
entities={e["id"]:e for e in t["entities"]}
proof_ids={}
for name in ("malloc","free"):
    candidates=[e for e in entities.values() if e["kind"]=="function" and e["name"]==name]
    assert len(candidates)==1 and not candidates[0]["defined"],candidates
    identity=candidates[0]["id"]
    line=next(i for i,text in enumerate(role.read_text().splitlines(),1) if 'extern "C"' in text and name+"(" in text)
    declarations=[x for x in t["declarations"] if x["entityId"]==identity]
    assert len([x for x in declarations if Path(x["file"]).resolve(strict=True)==role and x["line"]==line])==1
    assert all(Path(x["file"]).resolve(strict=True)==role for x in declarations),declarations
    calls=[x for x in t["expressions"] if x["directCall"] and x["entityId"]==identity]
    assert any(Path(x["file"]).resolve(strict=True)==src.resolve(strict=True) for x in calls)
    assert any(Path(x["file"]).resolve(strict=True)==actual["owned_char_storage.hpp"].resolve(strict=True) for x in calls)
    proof_ids[name]={"entity":identity,"declarationLine":line,"typedCalls":len(calls)}
symbols=subprocess.run(["/usr/bin/readelf","-Ws",obj],capture_output=True,text=True,check=True).stdout
(out/"witness-symbols.txt").write_text(symbols)
for name in ("malloc","free"):
    assert len(re.findall(r"\bUND\s+"+name+r"\s*$",symbols,re.M))==1
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",app])
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert proof["sdkCstdlibMembersDecoded"]==4 and proof["sdkCstdlibMembersSelected"]==1
assert Path(proof["sdkCstdlibArchive"]).resolve(strict=True)==(selected/"freestanding-cstdlib/libcxrt-cstdlib.a").resolve(strict=True)
r,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
assert r.stdout==r.stderr==b""
maps={};extents=[];releases=0
for line in raw.splitlines():
    m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
    if m:
        assert m[2] not in maps;maps[m[2]]=int(m[1]);extents.append(int(m[1]))
    m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
    if m:
        assert maps.pop(m[1])==int(m[2]);releases+=1
# One actual direct allocator pair and two true reserve growths. The
# no-op and refused reserves must perform no extra allocation.
assert not maps and len(extents)==releases==3,(extents,releases,maps)
summary={"scope":"selected-native-allocation-role","installed":a.installed,"fullNativeStrictSelfBootstrapAccepted":False,
         "actualProviderDeclarations":proof_ids,"actualReserveGrowths":2,"actualReserveNoops":2,
         "actualReserveRefusals":1,"actualMappings":len(extents),"actualReleases":releases,"mappedExtents":extents,
         "objectBytes":obj.stat().st_size,"typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "requiredInputs":sorted(map(str,expected)),"link":proof,"actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
