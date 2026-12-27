#!/usr/bin/env python3
"""Selected actual C base-provider memchr C++ const/mutable exposure."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--installed",action="store_true")
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;source_root=a.source_root.resolve(strict=True)
fixture=Path(__file__).resolve().parent/"fixtures/native_memchr_api"
src=fixture/"main.cpp";out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
source_headers=source_root/"sdk/native-minimal/include"
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0"]
headers={}
for name in ("string.h","cstring"):
    headers[name]=(sdk/"sysroot/usr/include"/name) if a.installed else source_headers/name
    if a.installed: assert headers[name].read_bytes()==(source_headers/name).read_bytes()
if not a.installed:
    # Only two actual modified project-owned files, everything else must
    # resolve to the matching selected SDK (not ambient source headers).
    overlay=out/"source-headers";overlay.mkdir()
    for name in headers:
        p=overlay/name;p.write_bytes(headers[name].read_bytes());headers[name]=p
    base+=["-I"+str(overlay)]
archive=sdk/"sysroot/usr/lib/libcxrt-minimal.a"
symbols=subprocess.run(["/usr/bin/nm","-A",archive],check=True,capture_output=True,text=True).stdout
(out/"actual-provider-symbols.txt").write_text(symbols)
providers=[l for l in symbols.splitlines() if re.search(r"\bT memchr$",l)]
assert len(providers)==1 and ":string.obj:" in providers[0],providers
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
actions={};start=time.monotonic_ns()
def run(label,argv,rc):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
    actions[label]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-t}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert r.returncode==rc,(label,r.stderr)
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    return r
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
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
expected={q.resolve(strict=True) for q in headers.values()}
assert expected|{src.resolve(strict=True)}<=physical
assert all(q in expected or q==src.resolve(strict=True) or q.is_relative_to(sdk/"sysroot") for q in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws",obj],check=True,capture_output=True,text=True).stdout
(out/"consumer-symbols.txt").write_text(raw)
assert len(re.findall(r"\bUND[ \t]+memchr$",raw,re.M))==1
entities=[e for e in t["entities"] if e["kind"]=="function" and e["name"]=="memchr"]
actual=[]
for e in entities:
    calls=[x for x in t["expressions"] if x["directCall"] and x["entityId"]==e["id"]]
    if calls: actual.append({"entityId":e["id"],"defined":e["defined"],"directCalls":len(calls)})
assert any(not e["defined"] for e in actual) and any(e["defined"] for e in actual),actual
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",app],0)
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert Path(proof["sdkRuntimeArchive"]).resolve(strict=True)==archive.resolve(strict=True)
assert proof["sdkRuntimeMembersSelected"]>=1
r=run("target",[app],42)
assert r.stdout==r.stderr==b""
if not a.installed:
    for label,source,flags in (("const-write",fixture/"const_write.cpp",[]),("strict-refusal",src,["--strict","--safety-report="+str(out/"strict.safety.jsonl")])):
        bad=out/(label+".obj");gd=out/(label+".diagnostics.json")
        run(label,[*base,*flags,"--diagnostic-facts="+str(gd),"-c",source,"-o",bad],1)
        v=json.loads(gd.read_text())
        assert not bad.exists() and not v["accepted"] and v["complete"] and v["diagnosticCount"]>0
        if label=="const-write":
            assert any(x["stage"]=="semantic" and x["location"]["line"]==4 and
                       Path(x["location"]["file"]).resolve(strict=True)==source.resolve(strict=True)
                       for x in v["diagnostics"])
        else:
            assert any(x.get("code")=="CXN0001" for x in v["diagnostics"])
summary={"scope":"native-existing-base-memchr-api","fullNativeStrictSelfBootstrapAccepted":False,
         "installed":a.installed,"actualProviderSymbol":providers[0],"apiEntities":actual,
         "actualByteRange":256,"exhaustiveChecks":512,"additionalRuntimeGroups":9,
         "objectBytes":obj.stat().st_size,"imageBytes":app.stat().st_size,"typedWork":t["work"],
         "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "link":proof,"actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
