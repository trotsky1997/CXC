#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual two current pinned-read source owners, independently compiled under selected v2."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-wave","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--discovery-only-after",type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp163-selected-pinned-regular-read-runtime" and driver.stat().st_size==37776984
header=sdk/"sysroot/usr/lib/cxc/freestanding-fs-paths/include/cx/native_pinned_regular_read_linux.hpp"
assert header.stat().st_size==2805
prior=a.prior_wave.resolve(strict=True)
spec=[
 ("native_sdk_discovery","dev/src/driver/native_sdk_discovery.cpp",78357,"_ZN6driver19discover_native_sdkERKSsS1_bbbbbbbbb",13),
 ("native_module_bmi","dev/src/driver/native_module_bmi.cpp",8530,"_ZN6driver22read_native_module_bmiERKSsRNS_15NativeModuleBmiERNS_19NativeModuleBmiWorkERSsm",5),
]
if a.discovery_only_after:
    actual=a.discovery_only_after.resolve(strict=True)
    old=json.loads((actual/"native_sdk_discovery/observation.json").read_text())
    bmi=json.loads((actual/"native_module_bmi/observation.json").read_text())
    assert old["rc"]==1 and old["sourceBytes"]==78024 and old["argv"][0]==str(driver)
    assert old["actualDiagnostics"]["diagnostics"][0]["message"]=="no viable assignment operator for the class object"
    assert old["actualDiagnostics"]["diagnostics"][0]["location"]["line"]==95
    assert bmi["rc"]==0 and bmi["objectBytes"]==(actual/"native_module_bmi/actual.obj").stat().st_size==140368
    spec=spec[:1]
for name,rel,n,demand,line in spec:
    old=json.loads((prior/name/"observation.json").read_text())
    assert old["rc"]==1 and old["demand"]==demand and old["flags"]==[] and not (prior/name/"actual.obj").exists()
    g=old["actualDiagnostics"]
    assert g["diagnosticCount"]==1 and g["diagnostics"][0]["message"]=="include file not found" and g["diagnostics"][0]["location"]["line"]==line
    assert (root/rel).stat().st_size==n
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
report={"scope":"ordinary-native-current-pinned-reader-owner-wave","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "selectedPinnedHeader":str(header),"priorWave":str(prior),"discoveryOnlyAfter":str(a.discovery_only_after) if a.discovery_only_after else None,"actions":{},"linkActions":0,"targetActions":0,"strictClaim":False}
def save():(out/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
    "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
for name,rel,n,demand,_ in spec:
    folder=out/name;folder.mkdir()
    src=root/rel;obj=folder/"actual.obj";typed=folder/"typed.json";deps=folder/"dependencies.json";diag=folder/"diagnostics.json"
    argv=[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    ob={"source":str(src),"sourceBytes":n,"demand":demand,"argv":argv,"attempted":1,"linkActions":0,"targetActions":0}
    report["actions"][name]=ob
    def record():(folder/"observation.json").write_text(json.dumps(ob,indent=2)+"\n");save()
    record();trace=folder/"compile.trace";start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],
        cwd=folder,env=env,capture_output=True,timeout=120)
    ob.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-start)
    (folder/"stdout").write_bytes(q.stdout);(folder/"stderr").write_bytes(q.stderr);record()
    tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
    if q.returncode:
        assert not obj.exists()
        if diag.exists():ob["actualDiagnostics"]=json.loads(diag.read_text())
        ob["actualStderr"]=q.stderr.decode(errors="replace");record()
        if any(x in ob["actualStderr"] for x in ("driver identity mismatch","invalid sysroot","unknown option","unrecognized option")):break
        continue
    t,d,g=(json.loads(x.read_text()) for x in (typed,deps,diag))
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    assert d["objectBytes"]==obj.stat().st_size
    actual=set()
    for row in d["inputs"]:
        p=Path(row["path"]);s=p.stat();assert (s.st_dev,s.st_ino,s.st_size)==(row["device"],row["inode"],row["bytes"]);actual.add(p.resolve(strict=True))
    assert src in actual and header in actual and all(x.is_relative_to(root) or x.is_relative_to(sdk/"sysroot") for x in actual)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (folder/"physical-symbols.txt").write_text(raw)
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(demand)+r"$",raw,re.M)
    ob.update(objectBytes=obj.stat().st_size,actualStrongRole=demand,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
        inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"]);record()
print(json.dumps(report));raise SystemExit(0 if len(report["actions"])==len(spec) and all(y["rc"]==0 for y in report["actions"].values()) else 1)
