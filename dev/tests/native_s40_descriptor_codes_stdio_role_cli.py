#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual descriptor signed constant helpers and role-specific FILE dependency."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--directory",type=Path,required=True)
p.add_argument("--fixture",choices=("strict","redirect","file"),required=True)
p.add_argument("--selected-output-only",action="store_true",
               help="only the changed installed output header's actual compile/dependency gate")
a=p.parse_args()
if a.selected_output_only and a.fixture!="redirect":
    p.error("--selected-output-only requires --fixture redirect")
root=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
fixture=root/"dev/tests/fixtures/native_descriptor_codes"/(a.fixture+".cpp")
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),"-O0"]
if a.fixture=="strict":
    base+=["-I",str(root/"sdk/runtime")]
else:
    base+=["-ffreestanding","--sdk-component=freestanding-runtime","-nostdinc","-nostdinc++","-I",str(root/"dev"),"-I",str(root/"dev/src")]
actions={};begin=time.monotonic_ns()
def run(name,argv,rc,events="execve,execveat,connect"):
    trace=out/(name+".trace");start=time.monotonic_ns()
    result=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,"-o",str(trace),*map(os.fspath,argv)],env=env,cwd=out,capture_output=True,timeout=120)
    actions[name]={"rc":result.returncode,"elapsedNs":time.monotonic_ns()-start}
    (out/(name+".stdout")).write_bytes(result.stdout);(out/(name+".stderr")).write_bytes(result.stderr)
    (out/(name+".exit")).write_text(str(result.returncode))
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
    assert result.returncode==rc,(name,result.stderr)
    return result,raw
obj=out/"witness.obj";app=out/"witness.app";facts=out/"link.json"
deps=out/"deps.json";typed=out/"typed.json"
proof=None
if a.fixture=="strict":
    safety=out/"safety.jsonl"
    run("compile",[*base,"--strict","--safety-report="+str(safety),"--dependency-facts="+str(deps),"-c",fixture,"-o",obj],0)
    rows=[json.loads(s) for s in safety.read_text().splitlines()]
    proof=next(r for r in rows if r["kind"]=="summary")
    assert proof["accepted"] and all(proof[k] for k in ("validatedLowIR","validatedABI","validatedMachine","validatedObject"))
    assert proof["objectBytes"]==obj.stat().st_size
    required={root/"sdk/runtime/native_descriptor_codes.hpp"}
else:
    run("compile",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",fixture,"-o",obj],0)
    t=json.loads(typed.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    required=({root/"sdk/runtime/native_descriptor_codes.hpp",root/"sdk/runtime/native_descriptor_linux.hpp",root/"dev/cxc_platform.h"} if a.fixture=="redirect" else {root/"dev/src/support/file_bytes.h"})
d=json.loads(deps.read_text())
assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
physical=set()
for x in d["inputs"]:
    path=Path(x["path"]);s=path.stat()
    assert (s.st_dev,s.st_ino,s.st_size)==(x["device"],x["inode"],x["bytes"])
    physical.add(path.resolve(strict=True))
assert required<=physical and fixture in physical
if a.fixture=="file":
    # This exact role does not use C stream conversion or fpos state;
    # verify actual physical dependency absence rather than infer it.
    assert {"stdio.hpp"}<={x.name for x in physical}
    assert not {"cstdio","mbstate.hpp","stdio_position.hpp"} & {x.name for x in physical},physical
if a.selected_output_only:
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-output/include/cx/native_output_api.hpp"
    stdio=sdk/"sysroot/usr/lib/cxc/freestanding-stdio/include/cx/stdio.hpp"
    assert selected.resolve(strict=True) in physical and stdio.resolve(strict=True) in physical
    assert not {"cstdio","mbstate.hpp","stdio_position.hpp","native_output.hpp"} & {x.name for x in physical},physical
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    summary={"scope":"native-descriptor-selected-output-dependency-only","fixture":a.fixture,
             "fullNativeStrictSelfBootstrapAccepted":False,
             "selectedOutput":str(selected),"selectedStdio":str(stdio),
             "physicalInputs":sorted(map(str,physical)),"objectBytes":obj.stat().st_size,
             "link":None,"target":None,"actions":actions,"elapsedNs":time.monotonic_ns()-begin}
    (out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
    print(json.dumps(summary))
    raise SystemExit(0)
run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
link=json.loads(facts.read_text())["proof"]
assert link["accepted"] and link["validatedInputs"] and link["validatedImage"]
assert obj.read_bytes()[:6]==app.read_bytes()[:6]==b"\x7fELF\x02\x01"
assert app.stat().st_size==link["executableBytes"]
events="execve,execveat,connect,mmap,munmap,openat,read,write,lseek,fcntl,dup2,close,unlink,rmdir,mkdir"
result,raw=run("target",[app],42,events)
assert not result.stdout and not result.stderr
calls={}
if a.fixture=="redirect":
    calls["dup2"]=[s for s in raw.splitlines() if re.search(r"\bdup2\(",s)]
    assert len(calls["dup2"])==5 and sum("EBADF" in s for s in calls["dup2"])==1,calls
    calls["duplicate"]=[s for s in raw.splitlines() if "F_DUPFD_CLOEXEC" in s]
    assert len(calls["duplicate"])>=3 and any("EBADF" in s for s in calls["duplicate"]),calls
    calls["rawFlags"]=[s for s in raw.splitlines() if "F_GETFD" in s]
    assert any("EBADF" in s for s in calls["rawFlags"]),calls
    assert re.search(r'write\(1, "A", 1\)\s+= 1',raw) and re.search(r'write\(2, "B", 1\)\s+= 1',raw)
elif a.fixture=="file":
    assert (out/"role.bin").read_bytes()==bytes((0,255,10,128))
    calls["lseek"]=[s for s in raw.splitlines() if re.search(r"\blseek\(",s)]
    assert calls["lseek"]
maps={};released=0;count=0
for line in raw.splitlines():
    m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
    if m:
        assert m[2] not in maps
        maps[m[2]]=int(m[1]);count+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
    if m:
        assert maps.pop(m[1])==int(m[2]);released+=1
assert not maps and count==released,(maps,count,released)
summary={"scope":"native-descriptor-codes-stdio-role","fixture":a.fixture,"fullNativeStrictSelfBootstrapAccepted":False,
         "ownerMaps":count,"ownerReleases":released,"physicalInputs":sorted(map(str,physical)),
         "objectBytes":obj.stat().st_size,"link":link,"strictProof":proof,"actualCalls":calls,
         "actions":actions,"elapsedNs":time.monotonic_ns()-begin}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
print(json.dumps(summary))
