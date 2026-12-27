#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""One actual current independent target parser owner; no link."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","historical-receipt","prior-target","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
def load(x):return json.loads(x.read_text())
prior=a.prior_target.resolve(strict=True);old=load(prior/"observation.json")
demand="_ZN6target5parseERKSsRN12target_model6TargetE"
assert old["argv"][0]==str(driver) and old["rc"]==0 and old["objectBytes"]==(prior/"actual.obj").stat().st_size==12536
assert demand in old["namedPhysicalImports"] and re.search(r"\bUND[ \t]+"+re.escape(demand)+r"$",(prior/"physical-symbols.txt").read_text(),re.M)
src=root/"dev/src/target/target.cpp";assert src.stat().st_size==1904
hist=[x for x in load(a.historical_receipt)["sourceInventory"] if x["relative"]=="dev/src/target/target.cpp"]
assert len(hist)==1 and hist[0]["flags"]==[]
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src"),*hist[0]["flags"],"--typed-facts="+str(typed),
      "--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
ob={"scope":"ordinary-native-current-target-parse-owner","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "source":str(src),"sourceBytes":1904,"sourceRole":hist[0]["id"],"priorTarget":str(prior),"demand":demand,"argv":argv,
    "attempted":1,"linkActions":0,"targetActions":0,"strictClaim":False}
def save():(out/"observation.json").write_text(json.dumps(ob,indent=2)+"\n")
save();trace=out/"compile.trace";start=time.monotonic_ns()
q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],
    cwd=out,env=env,capture_output=True,timeout=120)
ob.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-start)
(out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr);save()
tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
if q.returncode:
    assert not obj.exists()
    if diag.exists():ob["actualDiagnostics"]=load(diag)
    save();print(json.dumps(ob));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
t,d,g=(load(x) for x in (typed,deps,diag))
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
physical=set()
for x in d["inputs"]:
    p=Path(x["path"]);st=p.stat();assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"]);physical.add(p.resolve(strict=True))
assert src in physical and src.with_suffix(".h") in physical
initializer=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/initializer_list"
assert initializer in physical and initializer.stat().st_size==1252
assert all(x.is_relative_to(root/"dev") or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(demand)+r"$",raw,re.M)
ob.update(objectBytes=obj.stat().st_size,actualStrongRole=demand,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
    dependencyWork={k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")})
save();print(json.dumps(ob))
