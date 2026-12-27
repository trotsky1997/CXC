#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One current original outer compiler Native ordinary direct source observation."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","historical-receipt","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--retained",type=Path)
a=p.parse_args()
driver=a.compiler.resolve(strict=True); sdk=driver.parent.parent
root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
history=json.loads(a.historical_receipt.read_text())
old=[x for x in history["sourceInventory"] if x["id"]=="entry/cxc"]
assert len(old)==1 and old[0]["relative"]=="dev/cxc.cpp" and old[0]["flags"]==[]
src=root/"dev/cxc.cpp"; assert src.stat().st_size==95514
out=a.directory.resolve(); out.mkdir(parents=True,exist_ok=False)
rawdir=a.retained.resolve(strict=True) if a.retained else out
obj=rawdir/"actual.obj"; typed=rawdir/"typed.json";deps=rawdir/"dependencies.json";diag=rawdir/"diagnostics.json"
argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src"),*old[0]["flags"],
      "--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),
      "-c",str(src),"-o",str(obj)]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
ob={"scope":"ordinary-native-current-original-outer-entry","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "source":str(src),"sourceBytes":src.stat().st_size,"historicalConfiguredRole":old[0],
    "argv":argv,"attempted":1,"linkActions":0,"targetActions":0,"strictClaim":False,"wholeToolVerified":False}
def save(): (out/"observation.json").write_text(json.dumps(ob,indent=2)+"\n")
if a.retained:
    previous=json.loads((rawdir/"observation.json").read_text())
    assert previous["argv"]==argv and previous["rc"]==0 and previous["attempted"]==1
    assert previous["sourceBytes"]==ob["sourceBytes"] and previous["compilerBytes"]==ob["compilerBytes"]
    ob.update(rc=previous["rc"],elapsedNs=previous["elapsedNs"],attempted=0,retainedCompilerActions=1,retainedDirectory=str(rawdir))
    trace=rawdir/"compile.trace"
    q=None
else:
    save()
    trace=out/"compile.trace";start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    ob.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-start)
    (out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr); save()
tr=trace.read_text()
assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
if q is not None and q.returncode:
    assert not obj.exists()
    if diag.exists(): ob["actualDiagnostics"]=json.loads(diag.read_text())
    save();print(json.dumps(ob));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
t,d,g=(json.loads(x.read_text()) for x in (typed,deps,diag))
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f: h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
physical=set()
for x in d["inputs"]:
    path=Path(x["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
    physical.add(path.resolve(strict=True))
assert src in physical
repo_runtime_inputs={
    root/"sdk/runtime/native_descriptor_linux.hpp":1865,
    root/"sdk/runtime/kernel.hpp":524,
    root/"sdk/runtime/native_descriptor_codes.hpp":266,
    root/"sdk/runtime/include/cx/checked_descriptor_result.hpp":411,
}
actual_external={x for x in physical if not (x.is_relative_to(root/"dev") or x.is_relative_to(sdk/"sysroot"))}
assert actual_external==repo_runtime_inputs.keys()
assert all(x.stat().st_size==n for x,n in repo_runtime_inputs.items())
ob["repositoryRuntimeInputs"]={str(x):n for x,n in repo_runtime_inputs.items()}
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
exports=sorted(set(re.findall(r"^\s*\d+:\s+\w+\s+\d+\s+(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+\w+\s+\d+\s+(\S+)\s*$",raw,re.M)))
assert "main" in exports
ob.update(objectBytes=obj.stat().st_size,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
          strongDefinitions=exports,dependencyWork={k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")})
save();print(json.dumps(ob))
