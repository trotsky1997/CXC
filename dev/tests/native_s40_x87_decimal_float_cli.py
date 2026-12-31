#!/usr/bin/env python3
"""Actual x87 decimal provider plus unchanged affected binary32/64 controls."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):
    p.add_argument("--"+k,type=Path,required=True)
mode=p.add_mutually_exclusive_group()
mode.add_argument("--installed",action="store_true")
mode.add_argument("--provider-only",action="store_true")
mode.add_argument("--retained-provider",type=Path)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
fixture=Path(__file__).resolve().parent/"fixtures/native_x87_decimal_float"
src=fixture/"main.cpp";out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
source=root/"sdk/runtime/float_parse.cpp";source_headers=root/"sdk/runtime/include/cx"
selected=sdk/"sysroot/usr/lib/cxc/freestanding-cstdlib/include"
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"-ffreestanding","-O0"]
flags=[*base,"--sdk-component=freestanding-runtime"]
header_names=("float_parse.hpp","freestanding_cstdlib.hpp")
if a.installed:
    expected={selected/"cx"/n for n in header_names}
    assert all((selected/"cx"/n).read_bytes()==(source_headers/n).read_bytes() for n in header_names)
else:
    overlay=out/"source-headers";(overlay/"cx").mkdir(parents=True)
    for n in header_names:(overlay/"cx"/n).write_bytes((source_headers/n).read_bytes())
    expected={overlay/"cx"/n for n in header_names}
    # Broad selected cstdlib includes unchanged native_allocation_api
    # by sibling name; expose that real installed sibling only.
    flags+=["-I"+str(overlay),"-I"+str(selected/"cx")]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
actions={};start=time.monotonic_ns()
def run(label,argv,rc):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=180)
    (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
    actions[label]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-t}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert r.returncode==rc,(label,r.stderr)
    tr=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',tr)==[argv[0]] and "execveat(" not in tr and "connect(" not in tr
    return r
def compile_source(label,src,flags):
    obj=out/(label+".obj");typed=out/(label+".typed.json");deps=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json")
    run(label,[*flags,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
               "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
    t=json.loads(typed.read_text());d=json.loads(deps.read_text());g=json.loads(diag.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
    physical=set()
    for row in d["inputs"]:
        q=Path(row["path"]);st=q.stat()
        assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
        physical.add(q.resolve(strict=True))
    assert src.resolve(strict=True) in physical
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (out/(label+".readelf")).write_text(raw)
    return obj,t,d,physical,raw
provider_work=None
symbols=("strtof","strtod","atof","strtold")
if a.retained_provider:
    previous=a.retained_provider.resolve(strict=True)
    receipt=json.loads((previous/"observation.json").read_text())
    assert receipt["scope"]=="native-x87-provider-only" and receipt["providerAccepted"]
    assert receipt["actions"]["provider"]["argv"][0]==str(driver)
    assert receipt["actions"]["provider"]["rc"]==0
    pobj=previous/"provider.obj";provider_work=receipt["provider"]
    assert pobj.stat().st_size==provider_work["objectBytes"]
    pd=json.loads((previous/"provider.dependencies.json").read_text())
    pt=json.loads((previous/"provider.typed.json").read_text())
    assert pd["accepted"] and pd["complete"] and pt["accepted"] and pt["safety"]=="ordinary-native"
    assert Path(pd["source"])==source
    for row in pd["inputs"]:
        st=Path(row["path"]).stat()
        assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    raw=(previous/"provider.readelf").read_text()
    for symbol in symbols:
        assert len(re.findall(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M))==1
    objs=[pobj]
elif not a.installed:
    # Exact actual install_native_minimal.py CSTDLIB_MEMBERS provider flags:
    # selected core+errno only, true source runtime headers, no EH or stdinc.
    provider_flags=[*base,"-fno-exceptions","--sdk-component=freestanding-errno","-nostdinc","-nostdinc++",
                    "-I",root/"sdk/runtime/include"]
    pobj,pt,pd,physical,raw=compile_source("provider",source,provider_flags)
    assert {source_headers/n for n in ("float_parse.hpp","math_binary.hpp","errno.hpp")}<=physical
    assert all(q==source or q.is_relative_to(root/"sdk/runtime/include") or q.is_relative_to(sdk/"sysroot") for q in physical)
    for symbol in symbols:
        assert len(re.findall(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M))==1,symbol
        assert any(e["kind"]=="function" and e["name"]==symbol and e["defined"] for e in pt["entities"])
    machine=subprocess.run(["/usr/bin/objdump","-drwC",pobj],check=True,capture_output=True,text=True).stdout
    (out/"provider.machine").write_text(machine)
    provider_work={"objectBytes":pobj.stat().st_size,"typedWork":pt["work"],
                   "dependencyWork":{k:pd[k] for k in ("probeAttempts","inputBytes","inputIdentities")}}
    objs=[pobj]
    if a.provider_only:
        summary={"scope":"native-x87-provider-only","providerAccepted":True,
                 "fullNativeStrictSelfBootstrapAccepted":False,"provider":provider_work,
                 "actions":actions,"elapsedNs":time.monotonic_ns()-start}
        (out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
        print(json.dumps(summary))
        raise SystemExit(0)
else:
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-cstdlib/libcxrt-cstdlib.a"
    raw=subprocess.run(["/usr/bin/nm","-A",archive],check=True,capture_output=True,text=True).stdout
    (out/"selected-provider-symbols.txt").write_text(raw)
    for symbol in symbols:
        rows=[l for l in raw.splitlines() if re.search(r"\bT "+symbol+r"$",l)]
        assert len(rows)==1 and ":float_parse.obj:" in rows[0],rows
    objs=[]
obj,t,d,physical,raw=compile_source("consumer",src,flags)
prior=fixture.parent/"native_selected_decimal_float/main.cpp"
expected={q.resolve(strict=True) for q in expected}|{src.resolve(strict=True),
          prior.resolve(strict=True),(fixture/"midpoint_data.hpp").resolve(strict=True)}
assert expected<=physical
assert all(q in expected or q.is_relative_to(sdk/"sysroot") for q in physical)
for symbol in symbols:
    assert len(re.findall(r"\bUND[ \t]+"+symbol+r"$",raw,re.M))==1,symbol
    es=[e for e in t["entities"] if e["kind"]=="function" and e["name"]==symbol and not e["defined"]]
    assert len(es)==1 and any(x["directCall"] and x["entityId"]==es[0]["id"] for x in t["expressions"]),symbol
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*flags,obj,*objs,"--linker=cxclinker","--link-facts",link,"-o",app],0)
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert proof["sdkErrnoMembersSelected"]==1 and proof["sdkOutputMembersSelected"]==1
assert proof["sdkCstdlibMembersSelected"]==(1 if a.installed else 0)
q=run("target",[app],42)
assert q.stdout==b"NATIVE_DECIMAL_FLOAT_PASS controls=14 binary32=3 binary64=10 atof=1\n" and not q.stderr
summary={"scope":"native-selected-x87-decimal-runtime","installed":a.installed,
         "fullNativeStrictSelfBootstrapAccepted":False,"x87RuntimeChecks":28,
         "priorBinaryRegressionChecks":14,"midpointFractionDigits":16446,"stickyBeyondCap":25,
         "provider":provider_work,"retainedProvider":str(a.retained_provider) if a.retained_provider else None,"consumerBytes":obj.stat().st_size,"imageBytes":app.stat().st_size,
         "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "link":proof,"actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
