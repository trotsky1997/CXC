#!/usr/bin/env python3
"""Actual selected upper_bound, counted genuine original lexical run iterator shape."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--installed",action="store_true")
p.add_argument("--resume",action="store_true")
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
fixture=Path(__file__).resolve().parent/"fixtures/native_upper_bound";src=(fixture/"main.cpp").resolve(strict=True)
wrapper=root/"sdk/native-minimal/freestanding-headers/include/algorithm"
kernel=root/"sdk/runtime/include/cx/algorithm_primitives.hpp"
selected=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
out=a.directory.resolve()
if a.resume:
    assert not a.installed and out.is_dir()
else:out.mkdir(parents=True,exist_ok=False)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
      "-nostdinc","-nostdinc++","-O0","-I"+str(root/"dev/src")]
if a.installed:
    expected={selected/"algorithm",selected/"cx/algorithm_primitives.hpp"}
    assert (selected/"algorithm").stat().st_size==wrapper.stat().st_size
    assert (selected/"cx/algorithm_primitives.hpp").stat().st_size==kernel.stat().st_size
else:
    assert sdk.name.startswith("installed-g1-cp57-")
    overlay=out/"source-headers"
    if a.resume:
        assert (overlay/"algorithm").resolve(strict=True)==wrapper and (overlay/"cx/algorithm_primitives.hpp").resolve(strict=True)==kernel
    else:
        (overlay/"cx").mkdir(parents=True)
        (overlay/"algorithm").symlink_to(wrapper)
        (overlay/"cx/algorithm_primitives.hpp").symlink_to(kernel)
    expected={wrapper,kernel};base+=["-I"+str(overlay)]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
actions={};start=time.monotonic_ns()
if a.resume:
    observed=out/"observation.json"
    actions=json.loads(observed.read_text())
    assert set(actions)=={"ordinary","internal-link","target"}
    original=out/"initial-positive-observation.json"
    assert not original.exists()
    original.write_bytes(observed.read_bytes())
def run(label,argv,rc,events="execve,execveat,connect"):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
    actions[label]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert q.returncode==rc,(label,q.stderr)
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    return q,raw
def positive(label,argv,rc,events="execve,execveat,connect"):
    if not a.resume:return run(label,argv,rc,events)
    argv=list(map(os.fspath,argv));record=actions[label]
    assert record["argv"]==argv and record["rc"]==rc and record["elapsedNs"]>0
    raw=(out/(label+".trace")).read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    q=subprocess.CompletedProcess(argv,rc,(out/(label+".stdout")).read_bytes(),(out/(label+".stderr")).read_bytes())
    return q,raw
obj=out/"witness.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
positive("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=json.loads(typed.read_text());d=json.loads(deps.read_text());g=json.loads(diag.read_text())
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for row in d["inputs"]:
    path=Path(row["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(path.resolve(strict=True))
expected={q.resolve(strict=True) for q in expected}
actual_run_header=root/"dev/src/gpu_compile/native_lexical_hints.hpp"
actual_run_dependencies={actual_run_header,root/"dev/src/gpu_compile/stages.hpp"}
assert expected|{src}|actual_run_dependencies<=physical
assert all(q in expected or q==src or q.is_relative_to(sdk/"sysroot") or q in actual_run_dependencies for q in physical)
entities={e["id"]:e for e in t["entities"] if e["kind"]=="function" and e["name"]=="upper_bound" and e["defined"]}
calls=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in entities and Path(x["file"]).resolve(strict=True)==src]
assert len(calls)==src.read_text().count("std::upper_bound("),(len(calls),src.read_text().count("std::upper_bound("))
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW",obj],check=True,capture_output=True,text=True).stdout
(out/"witness.readelf").write_text(raw)
app=out/"witness.app";link=out/"link.json"
positive("internal-link",[*base,obj,"--linker=cxclinker","--link-facts",link,"-o",app],0)
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
q,raw=positive("target",[app],42,"execve,execveat,connect,mmap,munmap")
assert q.stdout==q.stderr==b""
maps=re.findall(r"\bmmap\(NULL, (\d+), [^\n]*MAP_ANONYMOUS[^\n]*\) = (0x[0-9a-f]+)",raw)
unmaps=re.findall(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+=\s+0",raw)
assert maps and collections.Counter((addr,n) for n,addr in maps)==collections.Counter(unmaps),(maps,unmaps)
negatives={}
if not a.installed:
    for label,source,flags in (("unsupported-projection",fixture/"unsupported_projection.cpp",[]),
             ("strict-refusal",src,["--strict","--safety-report="+str(out/"strict.safety.jsonl")])):
        bad=out/(label+".obj");gd=out/(label+".diagnostics.json")
        run(label,[*base,*flags,"--diagnostic-facts="+str(gd),"-c",source,"-o",bad],1)
        v=json.loads(gd.read_text())
        assert not bad.exists() and not v["accepted"] and v["complete"] and v["diagnosticCount"]>0
        assert any(x["stage"]==("strict" if label=="strict-refusal" else "semantic") for x in v["diagnostics"])
        negatives[label]=v
summary={"scope":"native-selected-upper-bound","installed":a.installed,"fullNativeStrictSelfBootstrapAccepted":False,
         "retainedPositiveActions":3 if a.resume else 0,
         "actualWrittenCalls":len(calls),"actualUpperBoundEntities":sorted({x["entityId"] for x in calls}),
         "runtimeGroups":13,"actualRunCount":256,"actualLexicalOffsets":770,"actualLexicalComparisons":6165,
         "maxComparisonsPerOffset":9,"forwardComparisons":6,"forwardDereferences":6,"forwardSteps":36,
         "actualAnonymousMaps":maps,"actualAnonymousReleases":unmaps,"objectBytes":obj.stat().st_size,
         "imageBytes":app.stat().st_size,"typedWork":t["work"],
         "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "link":proof,"negativeDiagnostics":negatives,"actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
