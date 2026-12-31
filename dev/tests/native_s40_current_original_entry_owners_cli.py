#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Current original outer-entry direct Native demanded source owners, no link."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","historical-receipt","outer","stages","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
def load(x):return json.loads(x.read_text())
outer=a.outer.resolve(strict=True)
o=load(outer/"observation.json");assert o["rc"]==0 and o["retainedCompilerActions"]==1 and o["objectBytes"]==887032 and o["argv"][0]==str(driver)
raw=(outer/"physical-symbols.txt").read_text()
original=Path(o["retainedDirectory"]);assert (original/"actual.obj").stat().st_size==887032
assert {"main"}==set(o["strongDefinitions"])
stages=a.stages.resolve(strict=True);st=load(stages/"observation.json");assert st["rc"]==0 and st["objectBytes"]==(stages/"actual.obj").stat().st_size==47848
assert st["argv"][0]==str(driver) and st["row"]["sourceBytes"]==3143
stages_symbol="_ZN3cxc11gpu_compile17gpu_backend_builtEv"
def strong(raw,symbol):return bool(re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(symbol)+r"$",raw,re.M))
assert stages_symbol in o["namedPhysicalImports"] and strong((stages/"physical-symbols.txt").read_text(),stages_symbol)
spec=[
 ("cppgm","entry/cxc_native","dev/cppgm.cpp",65918,["-Dmain=cxc_native_main"],"_Z15cxc_native_mainiPPc"),
 ("native_sdk_discovery","driver/native_sdk_discovery","dev/src/driver/native_sdk_discovery.cpp",78742,[],"_ZN6driver19discover_native_sdkERKSsS1_bbbbbbbbb"),
 ("native_module_bmi","driver/native_module_bmi","dev/src/driver/native_module_bmi.cpp",6775,[],"_ZN6driver22read_native_module_bmiERKSsRNS_15NativeModuleBmiERNS_19NativeModuleBmiWorkERSsm"),
 ("target","native/target","dev/src/native/target.cpp",181,[],"_ZN6native12parse_targetERKSsRN12target_model6TargetE"),
]
history=load(a.historical_receipt)
for name,role,rel,n,flags,symbol in spec:
    found=[x for x in history["sourceInventory"] if x["id"]==role]
    assert len(found)==1 and found[0]["relative"]==rel and found[0]["flags"]==flags,(role,found)
    assert symbol in o["namedPhysicalImports"] and re.search(r"\bUND[ \t]+"+re.escape(symbol)+r"$",raw,re.M)
    assert (root/rel).stat().st_size==n
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
summary={"scope":"ordinary-native-current-original-outer-entry-owner-wave","selectedSdk":str(sdk),
    "compilerBytes":driver.stat().st_size,"outerReceipt":str(outer),"retainedStagesReceipt":str(stages),
    "retainedStagesStrongRole":stages_symbol,"actions":{},"linkActions":0,"targetActions":0,
    "strictClaim":False,"wholeToolVerified":False}
def save():(out/"observations.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
for name,role,rel,n,flags,symbol in spec:
    src=root/rel;folder=out/name;folder.mkdir()
    obj=folder/"actual.obj";typed=folder/"typed.json";deps=folder/"dependencies.json";diag=folder/"diagnostics.json"
    argv=[*base,*flags,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
    ob={"source":str(src),"sourceBytes":n,"role":role,"flags":flags,"demand":symbol,"argv":argv,"attempted":1,
        "linkActions":0,"targetActions":0,"strictClaim":False}
    summary["actions"][name]=ob
    def record():(folder/"observation.json").write_text(json.dumps(ob,indent=2)+"\n");save()
    record()
    trace=folder/"compile.trace";start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
        "-o",str(trace),*argv],cwd=folder,env=env,capture_output=True,timeout=120)
    ob.update(rc=q.returncode,elapsedNs=time.monotonic_ns()-start)
    (folder/"stdout").write_bytes(q.stdout);(folder/"stderr").write_bytes(q.stderr);record()
    tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
    if q.returncode:
        assert not obj.exists()
        if diag.exists():ob["actualDiagnostics"]=load(diag)
        ob["actualStderr"]=q.stderr.decode(errors="replace");record()
        # Source-specific refusals do not invalidate the other independently
        # demanded source roles. A profile-wide refusal stops the whole wave.
        if any(x in ob["actualStderr"] for x in ("driver identity mismatch","invalid sysroot","unknown option","unrecognized option")):break
        continue
    t,d,g=(load(x) for x in (typed,deps,diag))
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    assert d["objectBytes"]==obj.stat().st_size
    physical=set()
    for x in d["inputs"]:
        path=Path(x["path"]);st=path.stat()
        assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
        physical.add(path.resolve(strict=True))
    assert src in physical
    outside=sorted(str(x) for x in physical if not (x.is_relative_to(root) or x.is_relative_to(sdk/"sysroot")))
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (folder/"physical-symbols.txt").write_text(raw)
    assert strong(raw,symbol)
    ob.update(objectBytes=obj.stat().st_size,actualStrongRole=symbol,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
        dependencyWork={k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},outsideRepositoryOrSelectedSdk=outside)
    record()
    assert not outside
print(json.dumps(summary))
raise SystemExit(0 if len(summary["actions"])==4 and all(x["rc"]==0 and "actualStrongRole" in x for x in summary["actions"].values()) else 1)
