#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected vector at typed boundary and unchanged fail-stop operations."""
import argparse, json, os, re, resource, shutil, signal, subprocess, time
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--directory",type=Path,required=True)
p.add_argument("--provider-receipt",type=Path)
p.add_argument("--installed",action="store_true",help="matching actual installed positive, prior direct trap controls retained")
a=p.parse_args()
if a.installed == bool(a.provider_receipt):
    p.error("use actual installed selection or its verified direct provider receipt")
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=Path(__file__).resolve().parents[2];out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
src=root/"dev/tests/fixtures/native_vector_at/main.cpp"
vector=root/"sdk/runtime/include/cx/native_vector.hpp"
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0"]
provider=None; prior=None; overlay=None
selected=sdk/"sysroot/usr/lib/cxc"
paths={"stdexcept":root/"sdk/native-minimal/freestanding-stdexcept/include/stdexcept",
       "cx/native_stdexcept.hpp":root/"sdk/runtime/include/cx/native_stdexcept.hpp",
       "cx/native_stdexcept_abi.hpp":root/"sdk/runtime/include/cx/native_stdexcept_abi.hpp"}
if a.installed:
    required={(selected/"freestanding-vector/include/cx/native_vector.hpp").resolve(strict=True)}
    required.update((selected/"freestanding-stdexcept/include"/x).resolve(strict=True) for x in paths)
    assert next(x for x in required if x.name=="native_vector.hpp").read_bytes()==vector.read_bytes()
else:
    receipt=a.provider_receipt.resolve(strict=True)
    prior=json.loads(receipt.read_text())
    provider=(receipt.parent/"provider.obj").resolve(strict=True)
    row=prior["provider"]
    assert row["rc"]==0 and Path(row["argv"][0]).resolve(strict=True)==driver
    assert str(provider) in row["argv"] and row["objectBytes"]==provider.stat().st_size
    assert str(root/"sdk/runtime/native_stdexcept.cpp") in row["argv"]
    assert prior["link"]["proof"]["accepted"] and prior["target"]["rc"]==42
    assert provider.read_bytes()[:6]==b"\x7fELF\x02\x01"
    for name in ("_ZTISt12out_of_range","_ZNSt12out_of_rangeC1EPKc"):
        assert name in (receipt.parent/"provider-elf.stdout").read_text()
    # Use exactly the proven provider's copied physical interface. Verify
    # it matches current actual product, not a different SDK revision.
    overlay=out/"source-headers";(overlay/"cx").mkdir(parents=True)
    for name,source in paths.items():
        prior_header=(receipt.parent/"source-headers"/name).resolve(strict=True)
        assert prior_header.read_bytes()==source.read_bytes()
        shutil.copy2(prior_header,overlay/name)
    shutil.copy2(vector,overlay/"cx/native_vector.hpp")
    required={(overlay/x).resolve(strict=True) for x in paths}
    required.add((overlay/"cx/native_vector.hpp").resolve(strict=True))
    base+=["-I",overlay]
actions={};start=time.monotonic_ns()
def run(name,argv,rc=0,events="execve,execveat,connect",trap=False):
    argv=list(map(os.fspath,argv));trace=out/(name+".trace");before=time.monotonic_ns()
    def no_core(): resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,"-o",str(trace),*argv],
                     cwd=out,env=env,capture_output=True,timeout=120,preexec_fn=no_core if trap else None)
    (out/(name+".stdout")).write_bytes(r.stdout);(out/(name+".stderr")).write_bytes(r.stderr)
    (out/(name+".exit")).write_text(str(r.returncode));raw=trace.read_text()
    actions[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-before}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    assert r.returncode==rc,(name,r.returncode,r.stderr)
    return r,raw

obj=out/"witness.obj";typed=out/"typed.json";dep=out/"deps.json"
run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(dep),"-c",src,"-o",obj])
t,d=json.loads(typed.read_text()),json.loads(dep.read_text())
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for row in d["inputs"]:
    q=Path(row["path"]);st=q.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(q.resolve(strict=True))
assert required|{src.resolve(strict=True)}<=physical
assert all(x==src.resolve(strict=True) or x.is_relative_to(sdk/"sysroot") or
           (overlay and x.is_relative_to(overlay)) for x in physical)
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,*([provider] if provider else []),"-o",app])
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
if a.installed:
    assert proof["sdkStdexceptMembersDecoded"]==proof["sdkStdexceptMembersSelected"]==1
    assert Path(proof["sdkStdexceptArchive"]).resolve(strict=True)==(selected/"freestanding-stdexcept/libcxrt-stdexcept.a").resolve(strict=True)
r,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
assert r.stdout==r.stderr==b""
maps={};allocations=releases=0
for line in raw.splitlines():
    m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
    if m:
        assert m[2] not in maps;maps[m[2]]=int(m[1]);allocations+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
    if m:
        assert maps.pop(m[1])==int(m[2]);releases+=1
symbols=subprocess.run(["/usr/bin/readelf","-Ws",obj],capture_output=True,text=True,check=True).stdout
(out/"witness-symbols.txt").write_text(symbols)
assert "_ZTISt12out_of_range" in symbols and "__cxa_allocate_exception" in symbols
assert proof["runtimeSupportObjects"]==1 and proof["runtimeEhMembers"]>=1
# Matching CP28 provider already released every actual mapping. Do not
# grandfather the earlier process-lifetime arena into the current gate.
assert not maps and allocations==releases and allocations>0,(maps,allocations,releases)
trap_count=0
if not a.installed:
    for name,arg in (("index-fail-stop","i"),("front-fail-stop","f"),("back-fail-stop","b")):
        r,raw=run(name,[app,arg],-signal.SIGILL,trap=True)
        assert "--- SIGILL " in raw and r.stdout==r.stderr==b""
        trap_count+=1
summary={"scope":"selected-native-vector-at","installed":a.installed,"fullNativeStrictSelfBootstrapAccepted":False,
         "typedBoundaryCatches":5,"ownerReleaseChecks":3,"failStopControls":trap_count,
         "retainedProvider":str(provider) if provider else None,"actualMappings":allocations,"actualReleases":releases,
         "outstandingMappings":0,"objectBytes":obj.stat().st_size,"link":proof,"typedWork":t["work"],
         "requiredInputs":sorted(map(str,required)),"dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
