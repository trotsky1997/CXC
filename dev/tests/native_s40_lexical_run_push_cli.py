#!/usr/bin/env python3
"""Actual production lexical run owner boundary, not full hint provider."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name.startswith("installed-g1-cp63-")
src=root/"dev/tests/fixtures/native_lexical_run_push/main.cpp";out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
prod=root/"dev/src/gpu_compile/native_lexical_hints.cpp"
assert prod.stat().st_size==4832 and prod.read_text().count("push_back(PhysicalLexRun{")==3
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
      "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
actions={};start=time.monotonic_ns()
def run(label,argv,rc,events="execve,execveat,connect"):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
    actions[label]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert q.returncode==rc,(label,q.returncode,q.stderr)
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]]
    assert "execveat(" not in raw and "connect(" not in raw
    return q,raw
def load(p):return json.loads(p.read_text())
obj=out/"witness.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and obj.stat().st_size==d["objectBytes"]
physical=set()
for x in d["inputs"]:
    path=Path(x["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"]);physical.add(path.resolve(strict=True))
needed={src,root/"dev/src/gpu_compile/native_lexical_hints.hpp",root/"dev/src/gpu_compile/stages.hpp"}
assert needed<=physical and all(x in needed or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW",obj],check=True,capture_output=True,text=True).stdout
(out/"witness.readelf").write_text(raw)
ids={e["id"] for e in t["entities"] if e["kind"]=="function" and e["defined"] and e["name"]=="push_back"}
calls=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in ids and Path(x["file"]).resolve()==src]
assert len(calls)==src.read_text().count(".push_back("),(len(calls),src.read_text().count(".push_back("))
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,obj,"--linker=cxclinker","--link-facts",link,"-o",app],0)
proof=load(link)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
q,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap");assert q.stdout==q.stderr==b""
maps=re.findall(r"\bmmap\(NULL, (\d+), [^\n]*MAP_ANONYMOUS[^\n]*\) = (0x[0-9a-f]+)",raw)
unmaps=re.findall(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+=\s+0",raw)
assert maps and collections.Counter((addr,n) for n,addr in maps)==collections.Counter(unmaps),(maps,unmaps)
summary={"scope":"ordinary-native-real-lexical-run-owned-aggregate-boundary","fullNativeStrictSelfBootstrapAccepted":False,
         "groups":6,"actualWrittenPushCalls":len(calls),"growthPerField":64,"fields":3,
         "objectBytes":obj.stat().st_size,"imageBytes":app.stat().st_size,"typedWork":t["work"],
         "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "actualOwnerMappings":maps,"actualOwnerReleases":unmaps,"link":proof,"actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
