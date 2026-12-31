#!/usr/bin/env python3
"""Actual original interchange left-shift source helper, no generic vector API."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--replay-retained",action="store_true")
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
src=Path(__file__).resolve().parent/"fixtures/native_interchange_word_shift/main.cpp"
header=root/"dev/src/lex/interchange_word_shift.h"
original=root/"dev/src/lex/interchange_float.cpp"
assert original.read_text().count("cxc::lex::detail::ShiftInterchangeWordsLeft(a, bits);")==1
out=a.directory.resolve()
if a.replay_retained:
    assert out.is_dir()
    retained=json.loads((out/"observation.json").read_text())
else:
    out.mkdir(parents=True,exist_ok=False)
    retained=None
flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
       "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
       "-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
actions={};start=time.monotonic_ns()
def run(label,argv,rc,events="execve,execveat,connect",expected=None):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    if a.replay_retained:
        from types import SimpleNamespace
        saved=retained[label]
        assert saved["argv"]==argv
        r=SimpleNamespace(returncode=saved["rc"],
                          stdout=(out/(label+".stdout")).read_bytes(),
                          stderr=(out/(label+".stderr")).read_bytes())
        actions[label]=saved
    else:
        r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,
                          "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
        (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
        actions[label]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-t}
        (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert r.returncode==rc,(label,r.stderr)
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==(expected or [argv[0]]) and "execveat(" not in raw and "connect(" not in raw
    return r,raw
obj=out/"witness.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("ordinary",[*flags,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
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
assert {src.resolve(strict=True),header.resolve(strict=True)}<=physical
assert all(q in (src.resolve(strict=True),header.resolve(strict=True)) or q.is_relative_to(sdk/"sysroot") for q in physical)
entities=[e for e in t["entities"] if e["kind"]=="function" and e["name"]=="ShiftInterchangeWordsLeft" and e["defined"]]
assert len(entities)==1
eid=entities[0]["id"]
calls=[x for x in t["expressions"] if x["directCall"] and x["entityId"]==eid]
assert len(calls)==5 and any(x["entityId"]==eid and Path(x["file"]).resolve(strict=True)==header.resolve(strict=True) for x in t["declarations"])
if a.replay_retained:
    raw=(out/"witness.readelf").read_text()
else:
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW",obj],check=True,capture_output=True,text=True).stdout
    (out/"witness.readelf").write_text(raw)
assert any("FUNC" in line and "LOCAL" in line and "ShiftInterchangeWordsLeft" in line for line in raw.splitlines())
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",app],0)
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
q,normal=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
assert q.stdout==q.stderr==b""
def maps(raw):
    active={};allocations=[];releases=0;failures=[]
    for l in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+|-1 ENOMEM)',l)
        if m:
            n=int(m[1]);result=m[2]
            if result.startswith("0x"):
                assert result not in active;active[result]=n;allocations.append(n)
            else:failures.append(n)
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',l)
        if m:
            assert active.pop(m[1])==int(m[2]);releases+=1
    return {"actualMaps":len(allocations),"actualReleases":releases,"extents":allocations,
            "failedMapExtents":failures,"outstandingAtExit":active}
normal_maps=maps(normal)
assert not normal_maps["failedMapExtents"]
# Exactly one task-owned child/exec, no PID, no parent or host changes.
prlimit=Path("/usr/bin/prlimit").resolve(strict=True);cap=8*1024*1024
limit="--as="+str(cap)+":"+str(cap)
q,failure=run("allocation-failure",[prlimit,limit,"--",app,"allocation-failure"],42,
              "execve,execveat,connect,mmap,munmap,prlimit64",[str(prlimit),str(app)])
assert q.stdout==q.stderr==b""
before,sep,body=failure.partition('execve("'+str(app)+'"')
assert sep and "RLIMIT_AS" in before and limit in before
failure_maps=maps(body)
# The logical resize requests 8MiB, but actual vector growth starts at
# exact range capacity3 and doubles until the requested limb count fits.
# The selected malloc forwards alignof16 / Block24 overhead 39 bytes.
# The physical larger request MUST fail; no successful large mapping.
logical_payload=cap
required=logical_payload//4
growth=3
while growth<required: growth*=2
assert growth==3*2**20
failed_extent=growth*4+39
assert failed_extent==12582951
assert failure_maps["failedMapExtents"]==[failed_extent]
assert failure_maps["extents"]==[51,96] and failure_maps["actualMaps"]==failure_maps["actualReleases"]==2
assert not failure_maps["outstandingAtExit"] and all(x<cap for x in failure_maps["extents"])
summary={"scope":"ordinary-native-original-interchange-word-shift","fullNativeStrictSelfBootstrapAccepted":False,
         "actualHelperEntity":eid,"actualHelperWrittenCalls":len(calls),
         "reservedCases":14,"emptyCase":1,"growthCase":1,"negativeLengthCase":1,
         "failedAllocationCase":1,"childAddressLimit":cap,"logicalPayload":logical_payload,
         "deniedPhysicalExtent":failed_extent,"actualGeometricLimbCapacity":growth,
         "normalMemory":normal_maps,"failureMemory":failure_maps,
         "objectBytes":obj.stat().st_size,"imageBytes":app.stat().st_size,"typedWork":t["work"],
         "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "link":proof,"actions":actions,"retainedReplay":a.replay_retained,
         "actualActionElapsedNs":sum(x["elapsedNs"] for x in actions.values()),
         "observerElapsedNs":time.monotonic_ns()-start}
(out/("observation-final.json" if a.replay_retained else "observation.json")).write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
